set(GD32 "${CMAKE_CURRENT_SOURCE_DIR}/gd32f4xx")

set(GD32_CMSIS "${GD32}/CMSIS/GD/GD32F4xx")
set(GD32_PERIPH "${GD32}/GD32F4xx_standard_peripheral")
# Select the SDK's 25 MHz crystal / 240 MHz core configuration for this board.
set(SYSTEM_SOURCE "${GD32_CMSIS}/Source/system_gd32f4xx.c")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${SYSTEM_SOURCE}")
file(READ "${SYSTEM_SOURCE}" SYSTEM_CODE)
string(REPLACE "#define __SYSTEM_CLOCK_168M_PLL_25M_HXTAL" "//#define __SYSTEM_CLOCK_168M_PLL_25M_HXTAL" SYSTEM_CODE "${SYSTEM_CODE}")
string(REPLACE "//#define __SYSTEM_CLOCK_240M_PLL_25M_HXTAL" "#define __SYSTEM_CLOCK_240M_PLL_25M_HXTAL" SYSTEM_CODE "${SYSTEM_CODE}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/system_gd32f4xx.c" CONTENT "${SYSTEM_CODE}" @ONLY)

add_library(gd32f4xx STATIC "${CMAKE_CURRENT_BINARY_DIR}/system_gd32f4xx.c")
foreach(driver gpio i2c misc rcu usart)
    target_sources(gd32f4xx PRIVATE "${GD32_PERIPH}/Source/gd32f4xx_${driver}.c")
endforeach()
target_include_directories(gd32f4xx SYSTEM PUBLIC "${GD32_CMSIS}/Include" "${GD32}/CMSIS" "${GD32_PERIPH}/Include")
target_compile_definitions(gd32f4xx PUBLIC GD32F470)
target_include_directories(gd32f4xx PUBLIC "${PROJECT_SOURCE_DIR}/src")
