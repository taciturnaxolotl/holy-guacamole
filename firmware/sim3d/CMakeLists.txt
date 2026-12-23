# The 3D simulator. Needs MuJoCo; the Python package holds all of it:
#   pip install mujoco
#   cmake -B build-sim3d -S sim3d && cmake --build build-sim3d
#   build-sim3d/run3d check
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
add_executable(run3d
    run3d.c
    world3d.c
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
target_include_directories(run3d PRIVATE ${SRC_DIR})
target_include_directories(run3d SYSTEM PRIVATE ${MUJOCO_DIR}/include)
target_compile_definitions(run3d PRIVATE _GNU_SOURCE)
target_compile_options(run3d PRIVATE -O2 -Wall -Wextra)
target_link_libraries(run3d PRIVATE ${MUJOCO_LIB} m)

# The Mac wheel's library asks for a framework that the wheel does not have.
if(APPLE)
    get_filename_component(MUJOCO_NAME ${MUJOCO_LIB} NAME)
    add_custom_command(TARGET run3d POST_BUILD COMMAND install_name_tool -change
        @rpath/mujoco.framework/Versions/A/${MUJOCO_NAME} @rpath/${MUJOCO_NAME} $<TARGET_FILE:run3d>)
endif()
