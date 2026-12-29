# Copyright (C) 2024, Syntacore Ltd.
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#     http://www.apache.org/licenses/LICENSE-2.0
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

cmake_minimum_required(VERSION 3.16)


# Match lists of miniboot and hal platforms
set(MINIBOOT_PLATFORMS "rv64_pmp_l3" "rv64_pmp_l2" "scr6" "scr5_rv64" "rv64_mpu_l2" "scr5_rv32" "rv32_mpu_l1" "scr1")
set(HAL_PLATFORMS      "scr9_l3"     "scr7_l2"     "scr6" "scr5_rv64" "scr4_rv64"   "scr5_rv32" "scr4_rv32"   "scr1")

function(get_hal_platform miniboot_platform)
    list(FIND MINIBOOT_PLATFORMS ${miniboot_platform} indx)
    if(indx GREATER_EQUAL 0)
        set(MINIBOOT_PLATFORM ${miniboot_platform} PARENT_SCOPE)
        list(GET HAL_PLATFORMS ${indx} hal_platform)
        set(PLATFORM ${hal_platform} PARENT_SCOPE)
    else()
        string(REPLACE ";" "\n   " MINIBOOT_PLATFORMS_STR "${MINIBOOT_PLATFORMS}")
        message(FATAL_ERROR " Error: Unsupported miniboot platform '${miniboot_platform}'.\n Available platforms are:\n   ${MINIBOOT_PLATFORMS_STR}\n")
    endif()
endfunction()


# Find corresponding hal platform before including cmake toolchain file
get_hal_platform(${PLATFORM})

# Include cmake toolchain file
include(${TOOLCHAIN_FILE})

# Set different offset for second stage bootloader for 32-bit platforms
if (TARGET_MARCH MATCHES "rv32")
    set(SECOND_BOOT_STAGE_OFFSET 0x400000UL)
endif()

include(${CMAKE_CURRENT_LIST_DIR}/version.cmake)

project(miniboot VERSION ${MINIBOOT_VERSION}
                 LANGUAGES C ASM
                 DESCRIPTION "Syntacore RISC-V Mini First Stage Bootloader")

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release")
endif()

option(INSTANT_BOOT         "Skip autoboot timeout and CLI and immediately boot to next stage" OFF)
option(GEN_MEM_FILES        "Generate .mem files" OFF)
option(CORES_SYNC           "Enable miniboot implementation of cores synchronization" ON)
option(JUMP_NEXT_STAGE      "If ON then use by default 'jump' command to start next stage, else use 'boot'" OFF)
option(FORCE_PRINT          "If ON forces console print" OFF)
option(SEMIHOSTING_EN       "Enable semihosting support" OFF)
option(SEMIHOSTING_PRINT_EN "Enable printing to debug console through semihosting" OFF)
option(LOG_COLOR_EN         "Enable colored output for logging" ON)


set(BOOL_OPTS INSTANT_BOOT XMODEM_SUPPORT CORES_SYNC JUMP_NEXT_STAGE SEMIHOSTING_EN SEMIHOSTING_PRINT_EN LOG_COLOR_EN)

set(CMAKE_VERBOSE_MAKEFILE ON)
set(CMAKE_EXECUTABLE_SUFFIX ".elf")
set(CMAKE_C_STANDARD 99)


set(HAL_PRINTF_LEVEL "2" CACHE STRING "HAL printf level")

# Platforms tweaking
set(PLF_LD_MEM "OCRAM")

# Enable xmodem protocol
set(XMODEM_SUPPORT ON)

if("${PLATFORM}" STREQUAL "scr1")
    set(PLF_SMP_HART_NUM 1)
    set(JUMP_NEXT_STAGE ON)
    set(HAL_PLATFORM_LD_SCRIPT "${SC_HAL_PATH}/platform/scr3_rv32/ocram.ld")
    configure_file(${HAL_PLATFORM_LD_SCRIPT} ${CMAKE_CURRENT_BINARY_DIR}/hal/ocram.ld )
endif()

if("${PLATFORM}" STREQUAL "scr4_rv32")
    set(PLF_SMP_HART_NUM 1)
    set(JUMP_NEXT_STAGE ON)
endif()

if("${PLATFORM}" STREQUAL "scr4_rv64")
    set(JUMP_NEXT_STAGE ON)
endif()

if("${PLATFORM}" STREQUAL "scr6")
    set(JUMP_NEXT_STAGE ON)
endif()

# Keep below setting all PLATFORM flags
if (FORCE_PRINT)
    unset(PLF_SKIP_CON_INIT)
    unset(PLF_PRINT_DISABLE)
endif()

if(EXISTS ${SC_HAL_PATH}/CMakeLists.txt)
    add_subdirectory(${SC_HAL_PATH} hal)
else()
    message(FATAL_ERROR "Ops, this not hal valid path.")
endif()

if(DEFINED PLATFORM_COMPILE_DEFINITIONS)
    target_compile_definitions(hal PUBLIC ${PLATFORM_COMPILE_DEFINITIONS})
endif()

set(OUTPUT_DIR "${CMAKE_BINARY_DIR}")

set(MINIBOOT_ELF "$<TARGET_FILE:${PROJECT_NAME}>")
set(MINIBOOT_MAP ${OUTPUT_DIR}/${PROJECT_NAME}.map)
set(MINIBOOT_BIN ${OUTPUT_DIR}/${PROJECT_NAME}.bin)
set(MINIBOOT_DUMP ${OUTPUT_DIR}/${PROJECT_NAME}.dump)
set(MINIBOOT_MEM ${OUTPUT_DIR}/${PROJECT_NAME}.mem)

add_executable(${PROJECT_NAME})

target_sources(${PROJECT_NAME} PRIVATE
    src/miniboot.c
    src/sysinfo.c
    src/cli.c
    src/cli_cmd.c
    src/memtest.c
    src/timer_test.c
    src/xxd.c
    src/memmodify.c
    src/rwsafe.c
    drivers/xilinx_spi.c
    drivers/mt25q.c
    src/cores_sync.c
    src/semihosting.c
    src/host.c
    src/log.c
)

if(DEFINED XMODEM_SUPPORT)
    target_sources(${PROJECT_NAME} PRIVATE src/xmodem.c)
endif()

target_include_directories(${PROJECT_NAME} PRIVATE
    include
    include/drivers
)

target_compile_options(${PROJECT_NAME} PRIVATE
    -Wall -Werror -Wno-error=cpp
    -mstrict-align
    -ffast-math
    -fomit-frame-pointer
    -fno-exceptions
    -ftls-model=local-exec
    -fno-asynchronous-unwind-tables
    -fno-unwind-tables
    -fdata-sections -ffunction-sections
    -fno-common
    -fno-builtin-printf
)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_options(${PROJECT_NAME} PRIVATE -Og)
elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
    target_compile_options(${PROJECT_NAME} PRIVATE -Os)
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE hal -lgcc -lc)

target_link_options(${PROJECT_NAME} PRIVATE
    -Wl,-Map=${MINIBOOT_MAP}
    -Wl,--gc-sections
    -Wl,--print-memory-usage
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJDUMP} -w -x -s -S ${MINIBOOT_ELF} > ${MINIBOOT_DUMP}
    COMMAND ${CMAKE_OBJCOPY} -S -O binary ${MINIBOOT_ELF} ${MINIBOOT_BIN}
    BYPRODUCTS ${MINIBOOT_BIN} ${MINIBOOT_DUMP}
)

if(GEN_MEM_FILES)
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_SOURCE_DIR}/scripts/gen_mem.sh ${CMAKE_OBJDUMP} ${MINIBOOT_ELF} ${MINIBOOT_BIN} ${MINIBOOT_MEM}
        BYPRODUCTS ${MINIBOOT_MEM}
    )
endif()

if(NOT DEFINED MINIBOOT_GIT_COMMIT)
    find_package(Git)
    if(GIT_FOUND AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
        execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            OUTPUT_VARIABLE GIT_TAG
            OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)

        execute_process(COMMAND ${GIT_EXECUTABLE} diff-index --name-only HEAD
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            OUTPUT_VARIABLE GIT_UNCOMMITED
            OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)

        if(GIT_UNCOMMITED)
            set(GIT_TAG "${GIT_TAG}-dirty")
        endif()

        set(MINIBOOT_GIT_COMMIT ${GIT_TAG})
    else()
        set(MINIBOOT_GIT_COMMIT "no git tag")
    endif()
endif()

# List of project definitions with values
set(PROJECT_VARS_WITH_VALUES MINIBOOT_VERSION MINIBOOT_GIT_COMMIT MINIBOOT_PLATFORM NEXT_BOOT_STAGE_ADDR
                             FDT_ADDR FDT_ADDR_OFFSET SECOND_BOOT_STAGE_ADDR SECOND_BOOT_STAGE_OFFSET
                             CLI_PROMPT AUTOBOOT_TIMEOUT XSPI_FLASH_BASE XSPI_FLASH_CS CORES_SYNC_TIMEOUT)

foreach(VAR IN LISTS PROJECT_VARS_WITH_VALUES)
    if(DEFINED ${VAR})
        target_compile_definitions(${PROJECT_NAME} PRIVATE ${VAR}=${${VAR}})
    endif()
endforeach()

if(DEFINED XSPI_FLASH_BASE AND DEFINED XSPI_FLASH_CS)
    target_compile_definitions(${PROJECT_NAME} PRIVATE XSPI_FLASH_EN)
endif()

# Boolean options
foreach(OPT IN LISTS BOOL_OPTS)
    if(${OPT})
        target_compile_definitions(${PROJECT_NAME} PRIVATE ${OPT})
    endif()
endforeach()
