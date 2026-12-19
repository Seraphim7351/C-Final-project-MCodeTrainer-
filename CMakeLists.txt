# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico2_w CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(MCodeTrainer C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

add_executable(MCodeTrainer MCodeTrainer.cpp)

pico_set_program_name(MCodeTrainer "MCodeTrainer")
pico_set_program_version(MCodeTrainer "0.1")

# Enable USB Serial output (disable UART)
pico_enable_stdio_usb(MCodeTrainer 1)
pico_enable_stdio_uart(MCodeTrainer 0)

# Link standard SDK + ADC (potentiometer) + PWM (dimmable LED)
target_link_libraries(MCodeTrainer
    pico_stdlib
    hardware_adc
    hardware_pwm
)

target_include_directories(MCodeTrainer PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
)

pico_add_extra_outputs(MCodeTrainer)
