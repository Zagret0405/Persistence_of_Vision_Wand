# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico_w CACHE STRING "Board type")

# cmake version
cmake_minimum_required(VERSION 3.13)

# include the sdk.cmake file
include(pico_sdk_import.cmake)

# give the project a name (anything you want)
project(MPU6050_IMU C CXX ASM)

# initialize the sdk
pico_sdk_init()

add_executable(MPU6050_IMU)

# must match with executable name and source file names
target_sources(MPU6050_IMU PRIVATE imu_demo.c tcp_server.c mpu6050.c)

pico_enable_stdio_usb(MPU6050_IMU 1)
# Add pico_multicore which is required for multicore functionality
target_link_libraries(MPU6050_IMU pico_stdlib pico_bootsel_via_double_reset pico_multicore hardware_pwm hardware_irq hardware_adc hardware_pio hardware_i2c hardware_spi hardware_clocks pico_cyw43_arch_lwip_threadsafe_background)

target_include_directories(MPU6050_IMU PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        )
# create map/bin/hex file etc.
pico_add_extra_outputs(MPU6050_IMU)