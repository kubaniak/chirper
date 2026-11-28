# Host-side unit tests: build and run the hardware-free parts of the firmware
# on your PC, with your PC's ordinary compiler. No Pico needed.
#
#   ./scripts/test.sh
#
# This is a separate CMake project from ../CMakeLists.txt on purpose: that one
# cross-compiles for the RP2040, this one compiles for the machine you are
# sitting at.
cmake_minimum_required(VERSION 3.13)
project(chirper_host_tests C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# The sanitizers make the program check itself as it runs: reading past the
# end of an array or overflowing a signed integer stops the test with a
# report, instead of silently "working". Invaluable when learning C.
option(CHIRPER_SANITIZE "Build tests with AddressSanitizer and UBSan" ON)

# Not every compiler ships the sanitizer runtime. Try it on a one-line program
# first, and carry on without if that fails to link.
if(CHIRPER_SANITIZE)
    include(CheckCSourceCompiles)
    set(CMAKE_REQUIRED_FLAGS "-fsanitize=address,undefined")
    set(CMAKE_REQUIRED_LINK_OPTIONS "-fsanitize=address,undefined")
    check_c_source_compiles("int main(void) { return 0; }" CHIRPER_HAVE_SANITIZERS)
    unset(CMAKE_REQUIRED_FLAGS)
    unset(CMAKE_REQUIRED_LINK_OPTIONS)
    if(NOT CHIRPER_HAVE_SANITIZERS)
        message(STATUS "Sanitizers not available with this compiler: building the tests without them")
        set(CHIRPER_SANITIZE OFF)
    endif()
endif()

set(FW ${CMAKE_CURRENT_LIST_DIR}/..)

# Everything in the firmware that does not touch hardware...
add_library(chirper_logic STATIC
    ${FW}/src/capture.c
    ${FW}/src/crc32.c
    ${FW}/src/decode.c
    ${FW}/src/frames.c
    ${FW}/src/presets.c
    ${FW}/src/region.c
    ${FW}/src/rssi_gate.c
    ${FW}/src/spectrum.c
    ${FW}/src/storage.c
    ${FW}/src/tx_budget.c
    ${FW}/src/ui.c
    ${FW}/drivers/debounce.c
    ${FW}/drivers/font5x7.c
    ${FW}/drivers/framebuffer.c
    # ...plus stand-ins for the two drivers that code depends on.
    fake_flash_store.c
    fake_ssd1306.c
    # ...and realistic test captures, shared by several tests and ui_preview.
    fixtures.c
)
target_include_directories(chirper_logic PUBLIC ${FW}/src ${FW}/drivers ${FW}/include .)
target_compile_options(chirper_logic PUBLIC -Wall -Wextra)
if(CHIRPER_SANITIZE)
    target_compile_options(chirper_logic PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(chirper_logic PUBLIC -fsanitize=address,undefined)
endif()

add_executable(chirper_tests
    test_main.c
    test_capture.c
    test_cc1101_calc.c
    test_crc32.c
    test_debounce.c
    test_decode.c
    test_frames.c
    test_framebuffer.c
    test_presets.c
    test_region.c
    test_rssi_gate.c
    test_spectrum.c
    test_storage.c
    test_tx_budget.c
    test_ui.c
)
target_link_libraries(chirper_tests chirper_logic)

# Draws the device's screens in your terminal. See docs/07.
add_executable(ui_preview ui_preview.c)
target_link_libraries(ui_preview chirper_logic)

enable_testing()
add_test(NAME chirper_tests COMMAND chirper_tests)
