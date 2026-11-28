cmake_minimum_required(VERSION 3.13)

# ---- Build options (override with -DNAME=value on the cmake command line) ----
# Which board the SDK should target. "pico" = the original RP2040 Pico.
if(NOT DEFINED PICO_BOARD)
    set(PICO_BOARD pico)
endif()
set(CHIRPER_REGION "EU" CACHE STRING "Regulatory region for the transmit allow-list: EU or US")
set(CHIRPER_FREQ_HZ "433920000" CACHE STRING "Carrier frequency in Hz (must suit your CC1101 module)")

set(CHIRPER_PULSE_RX "PIO" CACHE STRING "How pulses are captured: PIO (state machine + DMA) or IRQ (edge interrupt)")

if(NOT CHIRPER_REGION MATCHES "^(EU|US)$")
    message(FATAL_ERROR "CHIRPER_REGION must be EU or US, not '${CHIRPER_REGION}'")
endif()
if(NOT CHIRPER_PULSE_RX MATCHES "^(PIO|IRQ)$")
    message(FATAL_ERROR "CHIRPER_PULSE_RX must be PIO or IRQ, not '${CHIRPER_PULSE_RX}'")
endif()

# ---- Pico SDK ----------------------------------------------------------------
# The SDK must be pulled in before project(): it sets up the ARM cross-compiler.
if(NOT DEFINED ENV{PICO_SDK_PATH})
    message(FATAL_ERROR "PICO_SDK_PATH is not set. Run scripts/install-deps.sh and open a new terminal.")
endif()
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(chirper C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # gives VS Code IntelliSense the real flags

pico_sdk_init()

# ---- The firmware ------------------------------------------------------------
add_executable(chirper
    # Application: what the device does
    src/main.c
    src/app.c
    src/capture.c
    src/console.c
    src/crc32.c
    src/decode.c
    src/frames.c
    src/presets.c
    src/region.c
    src/rssi_gate.c
    src/spectrum.c
    src/storage.c
    src/tx_budget.c
    src/ui.c
    # Drivers: one file per piece of hardware
    drivers/buttons.c
    drivers/cc1101.c
    drivers/debounce.c
    drivers/flash_store.c
    drivers/font5x7.c
    drivers/framebuffer.c
    drivers/led.c
    drivers/pulse_tx.c
    drivers/ssd1306.c
)

# Assemble the PIO programs into C headers (pulse_tx.pio.h, ...) at build time.
pico_generate_pio_header(chirper ${CMAKE_CURRENT_LIST_DIR}/drivers/pulse_tx.pio)

# Two interchangeable implementations of drivers/pulse_rx.h. See that file.
if(CHIRPER_PULSE_RX STREQUAL "PIO")
    target_sources(chirper PRIVATE drivers/pulse_rx_pio.c)
    pico_generate_pio_header(chirper ${CMAKE_CURRENT_LIST_DIR}/drivers/pulse_rx.pio)
else()
    target_sources(chirper PRIVATE drivers/pulse_rx_irq.c)
endif()

target_include_directories(chirper PRIVATE include drivers src)
target_compile_options(chirper PRIVATE -Wall -Wextra)
target_compile_definitions(chirper PRIVATE
    CHIRPER_REGION_${CHIRPER_REGION}
    CHIRPER_FREQ_HZ=${CHIRPER_FREQ_HZ}u
)

# Each hardware_* library is the SDK's driver for one RP2040 peripheral.
target_link_libraries(chirper
    pico_stdlib
    hardware_spi      # CC1101
    hardware_i2c      # OLED
    hardware_pio      # pulse playback and capture
    hardware_dma      # pulse capture (PIO build)
    hardware_flash    # capture storage
    hardware_sync     # interrupts off while writing flash
    hardware_clocks
)

# printf goes to the USB serial port (shows up as a COM port / /dev/ttyACM0)
pico_enable_stdio_usb(chirper 1)
pico_enable_stdio_uart(chirper 0)

# Produce chirper.uf2 for drag-and-drop flashing
pico_add_extra_outputs(chirper)
