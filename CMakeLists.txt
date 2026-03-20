cmake_minimum_required(VERSION 3.16)
project(RosettaNext VERSION 0.3.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# ─── Host architecture detection ─────────────────────────────────────
if(NOT DEFINED HOST_ARCH)
    execute_process(
        COMMAND uname -m
        OUTPUT_VARIABLE HOST_ARCH
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
endif()

message(STATUS "Host architecture: ${HOST_ARCH}")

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

# ─── Compiler flags ──────────────────────────────────────────────────
add_compile_options(-Wall -Wextra -Wpedantic)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    add_compile_options(-g -O0 -DROSETTA_DEBUG=1)
else()
    add_compile_options(-O2)
endif()

# ─── Include path (shared across all modules) ────────────────────────
set(ROSETTA_INCLUDE_DIR ${CMAKE_SOURCE_DIR}/Include)

# ─── Library: shared utilities (Log, Hash) ────────────────────────────
set(LIBRARY_SOURCES
    Library/AArch64EmuLib/Log.c
    Library/AArch64EmuLib/Hash.c
)

# ─── CpuEmu module sources ───────────────────────────────────────────
set(CPUEMU_SOURCES
    CpuEmu/AArch64EmuCpu/CpuState.c
    CpuEmu/AArch64EmuCpu/Decoder.c
    CpuEmu/AArch64EmuCpu/Ir.c
    CpuEmu/AArch64EmuCpu/Translator.c
    CpuEmu/AArch64EmuCpu/Tcache.c
    CpuEmu/AArch64EmuCpu/ExecEngine.c
    CpuEmu/AArch64EmuCpu/Backend.c
    CpuEmu/AArch64EmuCpu/CpuModule.c
)

if(ROSETTA_HOST_ARCH STREQUAL "x86_64")
    list(APPEND CPUEMU_SOURCES CpuEmu/AArch64EmuCpu/Backend/X86_64/CodegenX86_64.c)
elseif(ROSETTA_HOST_ARCH STREQUAL "aarch64")
    list(APPEND CPUEMU_SOURCES CpuEmu/AArch64EmuCpu/Backend/AArch64/CodegenAArch64.c)
elseif(ROSETTA_HOST_ARCH STREQUAL "loong64")
    list(APPEND CPUEMU_SOURCES CpuEmu/AArch64EmuCpu/Backend/LoongArch64/CodegenLoong64.c)
elseif(ROSETTA_HOST_ARCH STREQUAL "riscv64")
    list(APPEND CPUEMU_SOURCES CpuEmu/AArch64EmuCpu/Backend/RiscV64/CodegenRiscV64.c)
endif()

# ─── DevEmu module sources ───────────────────────────────────────────
set(DEVEMU_SOURCES
    DevEmu/AArch64EmuDev/Memory/Memory.c
    DevEmu/AArch64EmuDev/Memory/Mmu.c
    DevEmu/AArch64EmuDev/Memory/Tlb.c
    DevEmu/AArch64EmuDev/Device/DeviceManager.c
    DevEmu/AArch64EmuDev/Device/Aic.c
    DevEmu/AArch64EmuDev/Device/Timer.c
    DevEmu/AArch64EmuDev/Device/Uart.c
    DevEmu/AArch64EmuDev/Device/NVMe.c
    DevEmu/AArch64EmuDev/Device/DeviceTree.c
    DevEmu/AArch64EmuDev/Apple/Pac.c
    DevEmu/AArch64EmuDev/Apple/SystemRegisters.c
    DevEmu/AArch64EmuDev/Uefi/UefiBoot.c
    DevEmu/AArch64EmuDev/DevModule.c
)

# ─── Loader module sources (entry point) ─────────────────────────────
set(LOADER_SOURCES
    Loader/AArch64EmuLoader/Config.c
    Loader/AArch64EmuLoader/ModuleLoader.c
    Loader/AArch64EmuLoader/Loader.c
)

# ─── Build target ────────────────────────────────────────────────────
add_executable(rosetta_next
    ${LOADER_SOURCES}
    ${CPUEMU_SOURCES}
    ${DEVEMU_SOURCES}
    ${LIBRARY_SOURCES}
)

target_include_directories(rosetta_next PRIVATE ${ROSETTA_INCLUDE_DIR})
target_link_libraries(rosetta_next PRIVATE m)

if(UNIX)
    target_link_libraries(rosetta_next PRIVATE pthread)
endif()
