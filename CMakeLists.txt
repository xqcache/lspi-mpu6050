cmake_minimum_required(VERSION 3.23)
project(lspi-mpu6050 VERSION 0.1.0 LANGUAGES C)

option(LSPI_BUILD_HOST "Build the Qt host application" OFF)
if(LSPI_BUILD_HOST)
    include(CTest)
    add_subdirectory(host)
    return()
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_C_FLAGS_DEBUG "-Og -g3")
add_compile_options(-ffunction-sections -fdata-sections)

add_subdirectory(thirdparty)
add_executable(lspi-mpu6050 lib/start.c lib/syscalls.c src/main.c src/mpu6050.c src/attitude.c src/gyro_calibration.c)
set_target_properties(lspi-mpu6050 PROPERTIES SUFFIX ".elf")
target_link_libraries(lspi-mpu6050 PRIVATE gd32f4xx m)
target_compile_options(lspi-mpu6050 PRIVATE -Wall -Wextra -Werror)
set(LINKER_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/lib/gd32f470zg.ld")
set_property(TARGET lspi-mpu6050 APPEND PROPERTY LINK_DEPENDS "${LINKER_SCRIPT}")
target_link_options(lspi-mpu6050 PRIVATE -nostartfiles --specs=nano.specs --specs=nosys.specs
    "-T${LINKER_SCRIPT}" "-Wl,--gc-sections,-Map=${CMAKE_CURRENT_BINARY_DIR}/lspi-mpu6050.map")
add_custom_command(TARGET lspi-mpu6050 POST_BUILD
    COMMAND "${CMAKE_OBJCOPY}" -O ihex "$<TARGET_FILE:lspi-mpu6050>" "${CMAKE_CURRENT_BINARY_DIR}/lspi-mpu6050.hex"
    COMMAND "${CMAKE_OBJCOPY}" -O binary "$<TARGET_FILE:lspi-mpu6050>" "${CMAKE_CURRENT_BINARY_DIR}/lspi-mpu6050.bin"
    VERBATIM)

find_program(OPENOCD_EXECUTABLE NAMES openocd)
if(NOT OPENOCD_EXECUTABLE)
    set(OPENOCD_EXECUTABLE openocd)
endif()

add_custom_target(flash
    COMMAND "${OPENOCD_EXECUTABLE}"
        -f interface/cmsis-dap.cfg -c "transport select swd"
        -f target/stm32f4x.cfg -c "adapter speed 1000"
        -c "gdb_port disabled; tcl_port disabled; telnet_port disabled"
        -c "program {$<TARGET_FILE:lspi-mpu6050>} verify reset exit"
    DEPENDS lspi-mpu6050
    COMMENT "Flashing and verifying lspi-mpu6050 via DAPLink"
    USES_TERMINAL
    VERBATIM)
