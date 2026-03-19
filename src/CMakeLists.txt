set(ROSETTA_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/include)

# 核心源文件
set(CORE_SOURCES
    core/cpu_state.c
    core/decoder.c
    core/ir.c
    core/translator.c
    core/tcache.c
    core/exec.c
)

# 内存管理
set(MEMORY_SOURCES
    memory/mmu.c
    memory/tlb.c
    memory/memory.c
)

# 设备模拟
set(DEVICE_SOURCES
    device/device.c
    device/aic.c
    device/timer.c
    device/uart.c
    device/devtree.c
)

# Apple 专有特性
set(APPLE_SOURCES
    apple/pac.c
    apple/sysreg.c
)

# UEFI 启动支持
set(UEFI_SOURCES
    uefi/uefi_boot.c
)

# 工具库
set(UTILS_SOURCES
    utils/log.c
    utils/hash.c
)

# 后端公共文件
set(BACKEND_SOURCES
    backend/backend.c
)

# 根据宿主机架构选择后端
if(ROSETTA_HOST_ARCH STREQUAL "x86_64")
    list(APPEND BACKEND_SOURCES backend/x86_64/codegen_x86_64.c)
elseif(ROSETTA_HOST_ARCH STREQUAL "aarch64")
    list(APPEND BACKEND_SOURCES backend/aarch64/codegen_aarch64.c)
elseif(ROSETTA_HOST_ARCH STREQUAL "loong64")
    list(APPEND BACKEND_SOURCES backend/loong64/codegen_loong64.c)
elseif(ROSETTA_HOST_ARCH STREQUAL "riscv64")
    list(APPEND BACKEND_SOURCES backend/riscv64/codegen_riscv64.c)
endif()

add_executable(rosetta_next
    main.c
    ${CORE_SOURCES}
    ${MEMORY_SOURCES}
    ${DEVICE_SOURCES}
    ${APPLE_SOURCES}
    ${UEFI_SOURCES}
    ${UTILS_SOURCES}
    ${BACKEND_SOURCES}
)

target_include_directories(rosetta_next PRIVATE ${ROSETTA_INCLUDE_DIR})
target_link_libraries(rosetta_next PRIVATE m)

# POSIX 支持（mmap, mprotect 等）
if(UNIX)
    target_link_libraries(rosetta_next PRIVATE pthread)
endif()
