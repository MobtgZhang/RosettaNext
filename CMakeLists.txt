cmake_minimum_required(VERSION 3.16)
project(RosettaNext VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 输出到当前构建目录下的 bin/ 和 lib/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# 检测宿主机架构
if(NOT DEFINED HOST_ARCH)
    execute_process(
        COMMAND uname -m
        OUTPUT_VARIABLE HOST_ARCH
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
endif()

message(STATUS "Host architecture: ${HOST_ARCH}")

# 架构标准化
if(HOST_ARCH STREQUAL "x86_64" OR HOST_ARCH STREQUAL "amd64")
    set(ROSETTA_HOST_ARCH "x86_64")
    add_definitions(-DROSETTA_HOST_X86_64=1)
elseif(HOST_ARCH STREQUAL "aarch64" OR HOST_ARCH STREQUAL "arm64")
    set(ROSETTA_HOST_ARCH "aarch64")
    add_definitions(-DROSETTA_HOST_AARCH64=1)
elseif(HOST_ARCH STREQUAL "loongarch64" OR HOST_ARCH STREQUAL "loong64")
    set(ROSETTA_HOST_ARCH "loong64")
    add_definitions(-DROSETTA_HOST_LOONG64=1)
elseif(HOST_ARCH STREQUAL "riscv64")
    set(ROSETTA_HOST_ARCH "riscv64")
    add_definitions(-DROSETTA_HOST_RISCV64=1)
else()
    message(FATAL_ERROR "Unsupported host architecture: ${HOST_ARCH}")
endif()

message(STATUS "RosettaNext backend: ${ROSETTA_HOST_ARCH}")

# 编译选项
add_compile_options(-Wall -Wextra -Wpedantic)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_options(-g -O0 -DROSETTA_DEBUG=1)
else()
    add_compile_options(-O2)
endif()

add_subdirectory(src)
