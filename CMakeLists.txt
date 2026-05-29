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


pico_add_extra_outputs(kvm)
