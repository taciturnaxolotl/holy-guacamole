# Native SITL simulator build. Links the EXACT estimation + control
# modules against a hand-rolled 2D rigid-disc plant and a raylib front-end
# so the real firmware logic can be test-driven with no hardware.

cmake_minimum_required(VERSION 3.13)
project(holy_guacamole_sim C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../src)
set(SIM_DIR ${CMAKE_CURRENT_SOURCE_DIR})

# Headless tools; they need nothing but a C compiler. `strategy` compares
# tactics, `tune` searches for the all-in-one driver's settings.
set(MATCH_SRCS
    ${SIM_DIR}/match.c
    ${SIM_DIR}/pilot.c
    ${SIM_DIR}/camera.c
    ${SIM_DIR}/plant.c
    ${SIM_DIR}/opponent.c
    ${SIM_DIR}/imu_synth.c
    ${SIM_DIR}/../brain/brain.c
    ${SRC_DIR}/math/linalg.c
    ${SRC_DIR}/estimation/imu_geom.c
    ${SRC_DIR}/estimation/meas_model.c
    ${SRC_DIR}/estimation/ekf.c
    ${SRC_DIR}/estimation/accel_cal.c
    ${SRC_DIR}/estimation/heading_ekf.c
    ${SRC_DIR}/control/drift.c
    ${SRC_DIR}/control/pid.c
    ${SRC_DIR}/app/control_loop.c
)
foreach(tool strategy tune)
    add_executable(${tool} ${SIM_DIR}/${tool}.c ${MATCH_SRCS})
    target_include_directories(${tool} PRIVATE ${SRC_DIR} ${SIM_DIR} ${SIM_DIR}/..)
    target_compile_definitions(${tool} PRIVATE _GNU_SOURCE)
    target_compile_options(${tool} PRIVATE -O2)
    target_link_libraries(${tool} PRIVATE m)
endforeach()

# Fits the plant to flight logs from the robot (docs/logging.md).
add_executable(logfit
    ${SIM_DIR}/logfit.c
    ${SIM_DIR}/log_fit.c
    ${SIM_DIR}/log_file.c
    ${SIM_DIR}/log_sim.c
    ${SIM_DIR}/plant.c
    ${SIM_DIR}/opponent.c
    ${SIM_DIR}/imu_synth.c
    ${SRC_DIR}/safety/fault_log.c
    ${SRC_DIR}/math/linalg.c
    ${SRC_DIR}/estimation/imu_geom.c
    ${SRC_DIR}/estimation/meas_model.c
    ${SRC_DIR}/estimation/ekf.c
    ${SRC_DIR}/estimation/imu_convert.c
    ${SRC_DIR}/estimation/accel_cal.c
    ${SRC_DIR}/estimation/heading_ekf.c
    ${SRC_DIR}/control/drift.c
    ${SRC_DIR}/control/pid.c
    ${SRC_DIR}/app/control_loop.c
)
target_include_directories(logfit PRIVATE ${SRC_DIR} ${SIM_DIR} ${SIM_DIR}/..)
target_compile_definitions(logfit PRIVATE _GNU_SOURCE)
target_compile_options(logfit PRIVATE -O2 -Wall -Wextra)
target_link_libraries(logfit PRIVATE m)

find_package(raylib QUIET)
if(NOT raylib_FOUND)
    message(STATUS "raylib not found: building only the headless strategy tool")
    return()
endif()

add_executable(drive
    ${SIM_DIR}/drive.c
    ${SIM_DIR}/zorro_input.c
    ${SIM_DIR}/plant.c
    ${SIM_DIR}/opponent.c
    ${SIM_DIR}/imu_synth.c
    ${SRC_DIR}/math/linalg.c
    ${SRC_DIR}/estimation/imu_geom.c
    ${SRC_DIR}/estimation/meas_model.c
    ${SRC_DIR}/estimation/ekf.c
    ${SRC_DIR}/estimation/imu_convert.c
    ${SRC_DIR}/estimation/accel_cal.c
    ${SRC_DIR}/estimation/heading_ekf.c
    ${SRC_DIR}/control/drift.c
    ${SRC_DIR}/control/pid.c
    ${SRC_DIR}/app/control_loop.c
)

target_include_directories(drive PRIVATE ${SRC_DIR} ${SIM_DIR})
if(APPLE)
    target_link_libraries(drive PRIVATE raylib m "-framework IOKit" "-framework CoreFoundation")
else()
    target_link_libraries(drive PRIVATE raylib m)
endif()

# Gamepad test harness (standalone, no firmware deps)
add_executable(pad_test ${SIM_DIR}/pad_test.c)
target_link_libraries(pad_test PRIVATE raylib m)

# Zorro visual mapper (IOKit + raylib)
if(APPLE)
    add_executable(zorro_mapper ${SIM_DIR}/zorro_mapper.c)
    target_link_libraries(zorro_mapper PRIVATE raylib m "-framework IOKit" "-framework CoreFoundation")

    # Automated Zorro HID detector (terminal-only, no raylib)
    add_executable(zorro_detect ${SIM_DIR}/zorro_detect.c)
    target_link_libraries(zorro_detect PRIVATE "-framework IOKit" "-framework CoreFoundation")
endif()
