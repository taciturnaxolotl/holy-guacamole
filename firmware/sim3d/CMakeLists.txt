# The 3D simulator. Needs MuJoCo; the Python package holds all of it:
#   pip install mujoco
#   cmake -B build-sim3d -S sim3d && cmake --build build-sim3d
#   build-sim3d/run3d check
#   build-sim3d/fights3d run 8 opponent=drum
# Or point -DMUJOCO_DIR at a folder with include/ and the library.

cmake_minimum_required(VERSION 3.13)
project(holy_guacamole_sim3d C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT MUJOCO_DIR)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    execute_process(
        COMMAND ${Python3_EXECUTABLE} -c "import mujoco, os; print(os.path.dirname(mujoco.__file__))"
        OUTPUT_VARIABLE MUJOCO_DIR OUTPUT_STRIP_TRAILING_WHITESPACE)
endif()
file(GLOB MUJOCO_LIB ${MUJOCO_DIR}/libmujoco.so* ${MUJOCO_DIR}/libmujoco.*dylib
     ${MUJOCO_DIR}/lib/libmujoco.*)
if(NOT MUJOCO_LIB)
    message(FATAL_ERROR "MuJoCo not found: pip install mujoco, or set MUJOCO_DIR")
endif()
list(GET MUJOCO_LIB 0 MUJOCO_LIB)

set(SRC_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../src)
set(SIM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../sim)
set(ROOT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(world3d STATIC
    world3d.c
    ${SRC_DIR}/math/linalg.c
    ${SRC_DIR}/estimation/imu_geom.c
    ${SRC_DIR}/estimation/meas_model.c
    ${SRC_DIR}/estimation/ekf.c
    ${SRC_DIR}/estimation/accel_cal.c
    ${SRC_DIR}/estimation/heading_ekf.c
    ${SRC_DIR}/estimation/attitude.c
    ${SRC_DIR}/control/drift.c
    ${SRC_DIR}/control/pid.c
    ${SRC_DIR}/app/control_loop.c
    ${SRC_DIR}/app/tricks.c
)
target_include_directories(world3d PUBLIC ${SRC_DIR})
target_include_directories(world3d SYSTEM PUBLIC ${MUJOCO_DIR}/include)
target_compile_definitions(world3d PUBLIC _GNU_SOURCE)
target_compile_options(world3d PUBLIC -O2 -Wall -Wextra)
target_link_libraries(world3d PUBLIC ${MUJOCO_LIB} m)

add_executable(run3d run3d.c)
target_link_libraries(run3d PRIVATE world3d)

# Whole matches, with the flat simulator's drivers.
add_executable(fights3d
    fights3d.c
    match3d.c
    ${SIM_DIR}/pilot.c
    ${SIM_DIR}/opponent.c
    ${SIM_DIR}/camera.c
    ${ROOT_DIR}/brain/brain.c
)
target_include_directories(fights3d PRIVATE ${SIM_DIR} ${ROOT_DIR})
target_link_libraries(fights3d PRIVATE world3d)

# The Mac wheel's library asks for a framework that the wheel does not have.
if(APPLE)
    get_filename_component(MUJOCO_NAME ${MUJOCO_LIB} NAME)
    foreach(program run3d fights3d)
        add_custom_command(TARGET ${program} POST_BUILD COMMAND install_name_tool -change
            @rpath/mujoco.framework/Versions/A/${MUJOCO_NAME} @rpath/${MUJOCO_NAME} $<TARGET_FILE:${program}>)
    endforeach()
endif()

# The same matches as a library, for learn/train.py.
add_library(guac_env SHARED
    learn/env.c
    match3d.c
    ${SIM_DIR}/pilot.c
    ${SIM_DIR}/opponent.c
    ${SIM_DIR}/camera.c
    ${ROOT_DIR}/brain/brain.c
)
target_include_directories(guac_env PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${SIM_DIR} ${ROOT_DIR})
set_target_properties(world3d PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(guac_env PRIVATE world3d)
if(APPLE)
    get_filename_component(MUJOCO_NAME ${MUJOCO_LIB} NAME)
    add_custom_command(TARGET guac_env POST_BUILD COMMAND install_name_tool -change
        @rpath/mujoco.framework/Versions/A/${MUJOCO_NAME} @rpath/${MUJOCO_NAME} $<TARGET_FILE:guac_env>)
endif()
