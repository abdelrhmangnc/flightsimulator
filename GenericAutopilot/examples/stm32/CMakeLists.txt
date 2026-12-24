# The helicopter-hold simulation on an STM32. See docs/stm32.md.
# Opened by itself, this builds a program for STM32F4 boards. Added to another project with add_subdirectory(), it
# gives the library gaf_stm32, and that project supplies the functions in Board.h.
cmake_minimum_required(VERSION 3.21)
if(NOT CMAKE_TOOLCHAIN_FILE AND NOT CMAKE_CXX_COMPILER)
    set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_LIST_DIR}/toolchain.cmake)
endif()
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE MinSizeRel CACHE STRING "MinSizeRel or Debug")
endif()
set(CMAKE_CXX_FLAGS_DEBUG_INIT "-Og -g") # without -Og the program does not fit into 512 KB
project(Gaf_stm32 LANGUAGES C CXX)
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_VERSION VERSION_LESS 11)
    message(FATAL_ERROR "GCC 11 or later is needed, because older versions cannot convert numbers to text and back")
endif()

if(PROJECT_IS_TOP_LEVEL)
    set(GAF_FLASH_KB 512 CACHE STRING "Flash memory of the chip")
    set(GAF_RAM_KB 128 CACHE STRING "Main RAM of the chip, without CCM")
    add_compile_options(-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
    add_link_options(-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
endif()
# -Wno-psabi: notes about mixing with code from GCC 6, which cannot happen here.
add_compile_options(-Wno-psabi -ffunction-sections -fdata-sections $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)

set(GAF_EMBEDDED ON)
include(../../cmake/Gaf_target.cmake)
add_subdirectory(../../src gaf)

add_library(gaf_stm32 STATIC Simulation_program.cpp System_configuration.cpp)
target_include_directories(gaf_stm32 PUBLIC ${CMAKE_CURRENT_LIST_DIR})
target_compile_options(gaf_stm32 PRIVATE -fno-exceptions)
target_link_libraries(gaf_stm32 PRIVATE GAF::runtime GAF::simulation gaf_options)

if(PROJECT_IS_TOP_LEVEL)
    set(script ${CMAKE_CURRENT_LIST_DIR}/stm32f4.ld)
    add_executable(gaf_stm32f4 Board_stm32f4.cpp)
    target_compile_options(gaf_stm32f4 PRIVATE -fno-exceptions)
    target_link_libraries(gaf_stm32f4 PRIVATE gaf_stm32 gaf_options)
    target_link_options(gaf_stm32f4 PRIVATE
        -T${script} -nostartfiles --specs=nano.specs -Wl,--gc-sections -Wl,--fatal-warnings -Wl,--orphan-handling=error -Wl,-Map=gaf_stm32f4.map
        -Wl,--defsym=flash_size=${GAF_FLASH_KB}K -Wl,--defsym=ram_size=${GAF_RAM_KB}K -Wl,--print-memory-usage)
    set_target_properties(gaf_stm32f4 PROPERTIES LINK_DEPENDS ${script})
endif()
