cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME Sound)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Minimal CMSIS-DSP setup for TDOA (q15 CFFT @ 512)
add_library(cmsis_dsp_min STATIC
        CMSIS-DSP/Source/TransformFunctions/arm_cfft_q15.c
        CMSIS-DSP/Source/TransformFunctions/arm_cfft_radix4_q15.c
        CMSIS-DSP/Source/TransformFunctions/arm_bitreversal2.c
        CMSIS-DSP/Source/CommonTables/arm_common_tables.c
        CMSIS-DSP/Source/CommonTables/arm_const_structs.c
)
target_include_directories(cmsis_dsp_min PUBLIC
        CMSIS-DSP/Include
        Drivers/CMSIS/Include
        CMSIS-DSP/PrivateInclude
)
target_compile_definitions(cmsis_dsp_min PUBLIC
        ARM_MATH_CM3
)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME}
        App/Src/main_task.c
        App/Src/led.c
        App/Src/debug_uart.c
        App/Src/sound_detect.c
        App/Src/ui_screen.c
        App/Src/tdoa_localization.c)

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
file(GLOB LIB_SOURCES CONFIGURE_DEPENDS
        Lib/Src/*.c
)

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
        ${LIB_SOURCES}
    # Add user sources here
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
        App/Inc
        Lib/Inc
    # Add user defined include paths
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
        ARM_MATH_CM3
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx
    cmsis_dsp_min

    # Add user defined libraries
)
