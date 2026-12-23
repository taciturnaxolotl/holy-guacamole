cmake_minimum_required(VERSION 3.13)

# Export compile_commands.json so clangd resolves SDK headers.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(PICO_BOARD seeed_xiao_rp2350 CACHE STRING "Board type")

include(pico_sdk_import.cmake)

project(holy_guacamole C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(holy_guacamole
    src/main.c
    src/dshot/dshot.c
    src/crsf/crsf.c
    src/math/linalg.c
    src/estimation/ekf.c
    src/estimation/imu_geom.c
    src/estimation/meas_model.c
    src/estimation/imu_convert.c
    src/estimation/accel_cal.c
    src/estimation/spin_cal.c
    src/estimation/cal_store.c
    src/estimation/bias_cal.c
    src/estimation/heading_ekf.c
    src/imu/latch.c
    src/imu/imu_spi.c
    src/control/drift.c
    src/control/pid.c
    src/app/control_loop.c
    src/app/rc_command.c
    src/app/tricks.c
    src/led/head_led.c
    src/led/head_led_sched.c
    src/safety/watchdog.c
    src/safety/battery.c
    src/safety/rc_health.c
    src/safety/fault_log.c
    src/safety/log_store.c
    src/safety/log_flash.c
    src/safety/usb_log.c
    src/usb/usb_descriptors.c
)

# Generate PIO headers from .pio files
pico_generate_pio_header(holy_guacamole ${CMAKE_CURRENT_SOURCE_DIR}/src/dshot/dshot_bidir_600.pio)
pico_generate_pio_header(holy_guacamole ${CMAKE_CURRENT_SOURCE_DIR}/src/led/head_led.pio)

target_include_directories(holy_guacamole PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/usb   # tusb_config.h
)

# Saved flight logs start here in flash (safety/log_flash.c). Fail the build if
# the firmware ever grows into them.
set(LOG_AREA_OFFSET 0x6A000)
target_compile_definitions(holy_guacamole PRIVATE LOG_AREA_OFFSET=${LOG_AREA_OFFSET})
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/log_area.ld
    "ASSERT(__flash_binary_end <= 0x10000000 + ${LOG_AREA_OFFSET}, \"firmware overlaps the saved flight logs\")\n")
target_link_options(holy_guacamole PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/log_area.ld)

target_link_libraries(holy_guacamole PRIVATE
    pico_stdlib
    pico_multicore
    pico_flash
    hardware_flash
    hardware_pio
    hardware_spi
    hardware_adc
    hardware_uart
    hardware_dma
    hardware_irq
    tinyusb_device
)

pico_add_extra_outputs(holy_guacamole)

# Console over USB CDC, not UART: UART0 is dedicated to the CRSF receiver.
# Own TinyUSB directly (single owner in usb_log.c); no pico stdio on USB.
pico_enable_stdio_usb(holy_guacamole 0)
pico_enable_stdio_uart(holy_guacamole 0)
