/*
 * The MIT License (MIT)
 *
 * Copyright (c) 2026 Joe Burmeister
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 */

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <inttypes.h>

#include <pico/stdio_usb.h>

#include "hardware/gpio.h"
#include "hardware/uart.h"

#include "bsp/board_api.h"
#include "tusb.h"

#include "usb_descriptors.h"

//--------------------------------------------------------------------+
// MACRO CONSTANT TYPEDEF PROTYPES
//--------------------------------------------------------------------+

#define UART_ID uart0
#define BAUD_RATE 115200
#define DATA_BITS 8
#define STOP_BITS 1
#define PARITY    UART_PARITY_NONE

// We are using pins 0 and 1, but see the GPIO function select table in the
// datasheet for information on which other pins can be used.
#define UART_TX_PIN 0
#define UART_RX_PIN 1

#define BINKEYBOARD 1
#define BINMOUSE 2

void uart_task(void);

static bool process_keyboard(char *line, unsigned line_len);
static bool process_mouse(char *line, unsigned line_len);
static bool process_binary(char *line, unsigned line_len);
static bool process_version(char *line, unsigned line_len);
static bool process_help(char *line, unsigned line_len);

struct process_entry
{
	char key;
	bool (*cb)(char *line, unsigned line_len);
	const char *help;
};

static struct process_entry process_entries[] = {
	{'h', process_help, "help"},
	{'v', process_version, "version"},
	{'k', process_keyboard,
	"<modifier> <kc0> <kc1> <kc2> <kc3> <kc4> <kc5>\r\n\
	<kc1>-<kc5> are HID key codes.\r\n\
	<modifer> Bit Flags:\r\n\
	0 LEFT CTRL\r\n\
	1 LEFT SHIFT\r\n\
	2 LEFT ALT\r\n\
	3 LEFT GUI\r\n\
	4 RIGHT CTRL\r\n\
	5 RIGHT SHIFT\r\n\
	6 RIGHT ALT\r\n\
	7 RIGHT GUI"},
	{'m', process_mouse,  "<btns> <x> <y> <vert> <hoz>\r\n\
	<btns> Bits Flags:\r\n\
	0 Button-1\r\n\
	1 Button-2\r\n\
	2 Button-3\r\n\
	<x> & <y> are absolute positions\r\n\
	<vert> is vertical scroll wheel\r\n\
	<hoz> is horizontal scroll wheel"},
	{'b', process_binary, "<u8:type>\r\n\
	type 1 is keyboard: <u8:modifer><u8:kc0>-<u8:kc5>\r\n\
	type 2 is mouse: <u8:btns><u16:x><u16:y><u8:vert><u8:hoz>"},
	{0}
};



/*------------- MAIN -------------*/
int main(void)
{
	board_init();

	uart_init(UART_ID, 2400);
	gpio_set_function(UART_TX_PIN, UART_FUNCSEL_NUM(UART_ID, UART_TX_PIN));
	gpio_set_function(UART_RX_PIN, UART_FUNCSEL_NUM(UART_ID, UART_RX_PIN));

	int __unused actual = uart_set_baudrate(UART_ID, BAUD_RATE);
	uart_set_hw_flow(UART_ID, false, false);
	uart_set_format(UART_ID, DATA_BITS, STOP_BITS, PARITY);

	stdio_usb_init();

	// init device stack on configured roothub port
	tud_init(BOARD_TUD_RHPORT);

	printf("Start main loop\r\n");

	if (board_init_after_tusb) {
		board_init_after_tusb();
	}

	while (1) {
		tud_task(); // tinyusb device task

		uart_task();
	}
}

//--------------------------------------------------------------------+
// Device callbacks
//--------------------------------------------------------------------+

// Invoked when device is mounted
void tud_mount_cb(void)
{
	board_led_write(true);
}

// Invoked when device is unmounted
void tud_umount_cb(void)
{
	board_led_write(false);
}

// Invoked when usb bus is suspended
// remote_wakeup_en : if host allow us  to perform remote wakeup
// Within 7ms, device must draw an average of current less than 2.5 mA from bus
void tud_suspend_cb(bool remote_wakeup_en)
{
	(void)remote_wakeup_en;
	board_led_write(false);
}

// Invoked when usb bus is resumed
void tud_resume_cb(void)
{
	board_led_write(true);
}

// Invoked when sent REPORT successfully to host
// Application can use this to send the next report
// Note: For composite reports, report[0] is report ID
void tud_hid_report_complete_cb(uint8_t instance, uint8_t const* report, uint16_t len)
{
	(void) instance;
	(void) report;
	(void) len;
}

// Invoked when received GET_REPORT control request
// Application must fill buffer report's content and return its length.
// Return zero will cause the stack to STALL request
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t* buffer, uint16_t reqlen)
{
	(void) instance;
	(void) report_id;
	(void) report_type;
	(void) buffer;
	(void) reqlen;

	return 0;
}

// Invoked when received SET_REPORT control request or
// received data on OUT endpoint ( Report ID = 0, Type = 0 )
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id, hid_report_type_t report_type, uint8_t const* buffer, uint16_t bufsize)
{
	(void) instance;
	(void) report_id;
	(void) report_type;
	(void) buffer;
	(void) bufsize;
}


static bool process_keyboard(char *line, unsigned line_len)
{
	uint16_t tmp[7];
	uint8_t modifier;
	uint8_t keycode[6];

	(void)line;
	(void)line_len;

	int r = sscanf(line, "k %"SCNu16" %"SCNu16" %"SCNu16" %"SCNu16
	                               " %"SCNu16" %"SCNu16" %"SCNu16,
	               &tmp[0],
	               &tmp[1],&tmp[2],&tmp[3],
	               &tmp[4],&tmp[5],&tmp[6]);
	if (r != 7) {
		printf("Invalid keyboard line, sscanf %d != 7\r\n", r);
		return false;
	}

	for(unsigned n = 0; n < 7; n++)
		if (tmp[n] > 255) {
			printf("Invalid keyboard line values.\r\n");
			return false;
		}
	modifier = tmp[0];
	for(unsigned n = 0; n < 6; n++)
		keycode[n] = tmp[n+1];

	if (tud_hid_ready() && !tud_hid_keyboard_report(REPORT_ID_KEYBOARD, modifier, keycode)) {
		printf("Failed to report keyboard.\r\n");
		return false;
	}
	return true;
}

static bool process_mouse(char *line, unsigned line_len)
{
	/* Newlib doesn't support byte reading with sscanf, outside c99.*/
	uint8_t btns, vert, hoz;
	uint16_t btns_, vert_, hoz_;
	uint16_t x, y;

	(void)line_len;

	int r = sscanf(line, "m %"SCNu16" %"SCNu16" %"SCNu16" %"SCNu16" %"SCNu16,
	               &btns_, &x, &y, &vert_, &hoz_);
	if (r != 5) {
		printf("Invalid mouse line, sscanf %d != 5\r\n", r);
		return false;
	}

	if(btns_ > 255 || vert_ > 255 || hoz_ > 255) {
		printf("Invalid mouse line values\r\n");
		return false;
	}

	btns = btns_;
	vert = vert_;
	hoz = hoz_;

	if (tud_hid_ready() && !tud_hid_abs_mouse_report(REPORT_ID_MOUSE, btns, x, y, vert, hoz)) {
		printf("Failed to report mouse.\r\n");
		return false;
	}
	return true;
}

static bool process_binary(char *data, unsigned len)
{
	if (len != 8) {
		printf("Bad binary length.\r\n");
		return 0;
	}
	uint8_t * p = (uint8_t*)data;
	uint8_t type = p[0];
	if (type == BINKEYBOARD) {
		printf("Binary keyboard.\r\n");
		if (tud_hid_ready() && !tud_hid_keyboard_report(REPORT_ID_KEYBOARD, p[1], &p[2])) {
			printf("Failed to report keyboard.\r\n");
			return false;
		}
		return true;
	}
	if (type == BINMOUSE) {
		printf("Binary mouse.\r\n");
		if (tud_hid_ready() && !tud_hid_abs_mouse_report(REPORT_ID_MOUSE, p[1], *(uint16_t*)&p[2], *(uint16_t*)&p[4], p[6], p[7])) {
			printf("Failed to report mouse.\r\n");
			return false;
		}
		return true;
	}
	printf("Unknown type : %u\r\n", (unsigned)type);
	return false;
}

static bool process_version(char *line, unsigned line_len)
{
	(void)line;
	(void)line_len;
	uart_puts(UART_ID, "version:1\r\n");
	return true;
}

static bool process_help(char *line, unsigned line_len)
{
	(void)line;
	(void)line_len;
	for(unsigned n = 0; process_entries[n].key; ++n) {
		struct process_entry * entry = &process_entries[n];
		uart_putc(UART_ID, entry->key);
		uart_puts(UART_ID, " : ");
		uart_puts(UART_ID, entry->help);
		uart_puts(UART_ID, "\r\n");
	}
	return true;
}




//--------------------------------------------------------------------+
// UART TASK
//--------------------------------------------------------------------+
static bool process_line(char *line, unsigned line_len)
{
	if (!line_len)
		return false;
	char c = tolower(line[0]);

	if (line[1] != ' ' && line[1])
		return false;

	for(unsigned n = 0; process_entries[n].key; ++n) {
		struct process_entry * entry = &process_entries[n];
		if (entry->key == c)
			return entry->cb(line, line_len);
	}
	return false;
}


void uart_task(void)
{
	static char line[1024];
	static unsigned line_len = 0;
	static bool is_bin = false;

	if (!uart_is_readable(UART_ID))
		return;

	static bool led_on = true;

	board_led_write(led_on);
	led_on = !led_on;

	char c = uart_getc(UART_ID);

	if (is_bin) {
		line[line_len++] = c;
		if ((int)line_len == 8) {
			if (process_binary(line, line_len))
				uart_puts(UART_ID, "OK\r\n");
			else
				uart_puts(UART_ID, "ERROR\r\n");
			line_len = 0;
			is_bin = false;
		}
		return;
	}

	if (!line_len && c == 'b') {
		printf("Binary message\r\n");
		is_bin = true;
		return;
	}

	if (c == '\r' || c == '\n') {
		if (!line_len)
			return;
		line[line_len] = 0;
		printf("line: \"%s\"\r\n", line);
		if (process_line(line, line_len))
			uart_puts(UART_ID, "OK\r\n");
		else
			uart_puts(UART_ID, "ERROR\r\n");
		line_len = 0;
	}
	else
		line[line_len++] = c;
	if (line_len == sizeof(line)) {
		line_len = 0;
		uart_puts(UART_ID, "ERROR\r\n");
	}
}
