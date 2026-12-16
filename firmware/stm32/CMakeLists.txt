# Firmware del espectrofotómetro de barrido: NUCLEO-F411RE, registros + CMSIS (sin HAL).
# Base: week-11/Parcial de stm32-course-mquicenoz (STM32Cube for VS Code, CMake + Ninja).
cmake_minimum_required(VERSION 3.20)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)
set(CMAKE_C_COMPILER_FORCED TRUE)
set(CMAKE_CXX_COMPILER_FORCED TRUE)

# Set target definition variables required by the toolchain file
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/target.cmake)

# Set the toolchain file for cross-compilation
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/gcc-arm-none-eabi.cmake)

project(spectro)
enable_language(C CXX ASM)
set(PROJECT_NAME spectro)
add_executable(${PROJECT_NAME})

# Flags, components and the base files (main.c, startup, syscall.c, sysmem.c)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/flags.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/components.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/files.cmake)

# ---- CMSIS, copied into the repo (Drivers/CMSIS) so it builds on any machine ----
set(CMSIS_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMSIS_ROOT}/Core/Include                    # core_cm4.h, cmsis_gcc.h...
    ${CMSIS_ROOT}/Device/ST/STM32F4xx/Include     # stm32f4xx.h, stm32f411xe.h
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Inc          # project headers
)

# Selects the device header inside stm32f4xx.h
target_compile_definitions(${PROJECT_NAME} PRIVATE
    STM32F411xE
)

target_sources(${PROJECT_NAME} PRIVATE
    # SystemInit(), called by the startup file before main()
    ${CMSIS_ROOT}/Device/ST/STM32F4xx/Source/Templates/system_stm32f4xx.c

    # Project modules: add each new .c here (main.c and startup are in cmake/files.cmake)
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/system.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/uart.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/i2c.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/tsl2561.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/oled.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/motor_car.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/motor_sweep.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/itr.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Src/app.c
)

# libm (asinf, tanf, log10f...) after the objects, so the linker resolves them
target_link_libraries(${PROJECT_NAME} m)
