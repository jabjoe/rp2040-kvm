Intro
=====
This is a HID input firmware for the RP2040 where the events are received as text over UART.

That UART text interface is single letter followed by arguments and the enter.
If you do 'h' and press enter you get the help:

    h : help
    v : version
    k : <modifier> <kc0> <kc1> <kc2> <kc3> <kc4> <kc5>
            <kc1>-<kc5> are HID key codes.
            <modifer> Bit Flags:
            0 LEFT CTRL
            1 LEFT SHIFT
            2 LEFT ALT
            3 LEFT GUI
            4 RIGHT CTRL
            5 RIGHT SHIFT
            6 RIGHT ALT
            7 RIGHT GUI
    m : <btns> <x> <y> <vert> <hoz>
            <btns> Bits Flags:
            0 Button-1
            1 Button-2
            2 Button-3
            <x> & <y> are absolute positions
            <vert> is vertical scroll wheel
            <hoz> is horizontal scroll wheel

There is also a debug virtual UART over the USB for debug messages.
There is an optional binary protocol, but testing shows it is kind of pointless.
