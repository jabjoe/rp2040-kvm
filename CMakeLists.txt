cmake_minimum_required(VERSION 3.13)

set(PICO_PLATFORM rp2040)
set(PICO_BOARD pico)

include ($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(kvm C CXX ASM)

pico_sdk_init()

add_executable(kvm)

target_sources(kvm PUBLIC
        ${CMAKE_CURRENT_LIST_DIR}/main.c
        ${CMAKE_CURRENT_LIST_DIR}/usb_descriptors.c
        )

target_include_directories(kvm PUBLIC
        ${CMAKE_CURRENT_LIST_DIR})

target_link_libraries(kvm PUBLIC pico_stdlib pico_unique_id tinyusb_device tinyusb_board)

target_compile_definitions(${PROJECT_NAME} PUBLIC
        PICO_STDIO_USB_ENABLE_RESET_VIA_VENDOR_INTERFACE=1
        PICO_STDIO_USB_RESET_INTERFACE_SUPPORT_MS_OS_20_DESCRIPTOR=1
        PICO_USB_RESET_MS_OS_20_DESCRIPTOR_ITF=3
        PICO_STDIO_USB_RESET_INTERFACE_MS_OS_20_DESCRIPTOR_ITF=3
        PICO_STDIO_USB_RESET_INTERFACE_SUPPORT_RESET_TO_BOOTSEL=1
        PICO_STDIO_USB_RESET_INTERFACE_SUPPORT_RESET_TO_FLASH_BOOT=1
        PICO_STDIO_USB_RESET_BOOTSEL_INTERFACE_DISABLE_MASK=0
        PICO_STDIO_USB_RESET_RESET_TO_FLASH_DELAY_MS=100
)

target_compile_options(kvm PUBLIC -Wall -Wextra -Werror)

pico_enable_stdio_usb(${PROJECT_NAME} 1)
pico_enable_stdio_uart(${PROJECT_NAME} 0)

pico_add_extra_outputs(kvm)
