#ifndef AARCH64_EMU_EXEC_H
#define AARCH64_EMU_EXEC_H

#include "Aarch64Emu/Types.h"
#include "Aarch64Emu/CpuState.h"
#include "Aarch64Emu/Memory.h"
#include "Aarch64Emu/Tcache.h"
#include "Aarch64Emu/Backend.h"
#include "Aarch64Emu/Device.h"

/*
 * 执行引擎
 *
 * 核心执行循环：fetch -> decode -> translate -> cache -> execute
 * HELPER_CALL (SMC/HVC/MSR/MRS 等) 通过 helper_fn 派发。
 */

typedef enum {
    EXEC_RUNNING,
    EXEC_HALTED,
    EXEC_EXCEPTION,
    EXEC_BREAKPOINT,
    EXEC_EXIT,
} exec_state_t;

/* 派发函数：(cpu, opcode, arg1, arg2)，由 backend 在 IR_HELPER_CALL 时调用 */
typedef void (*rosetta_helper_fn)(cpu_state_t *cpu, uint64_t opcode,
                                  uint64_t arg1, uint64_t arg2);

typedef struct exec_engine {
    cpu_state_t      *cpu;
    guest_memory_t   *mem;
    tcache_t          tcache;
    backend_t         backend;
    device_manager_t *devices;

    rosetta_helper_fn helper_fn;   /* 若非 NULL，backend 用其处理 IR_HELPER_CALL */

    exec_state_t      state;
    uint64_t          max_insns;   /* 0 = 无限制 */
    bool              single_step;
} exec_engine_t;

/* 供外部设置 UEFI 上下文，供 helper 内使用 (见 exec.c) */
void exec_set_uefi_context(void *uefi);

/* 供 backend 调用的统一派发入口 (SMC/HVC/MSR/MRS 等) */
void rosetta_helper_dispatch(cpu_state_t *cpu, uint64_t opcode,
                             uint64_t arg1, uint64_t arg2);

rosetta_status_t exec_engine_init(exec_engine_t *eng, cpu_state_t *cpu,
                                  guest_memory_t *mem,
                                  device_manager_t *devices);
void             exec_engine_destroy(exec_engine_t *eng);

/* 运行执行循环直到停止条件 */
rosetta_status_t exec_engine_run(exec_engine_t *eng);

/* 单步执行一条指令 */
rosetta_status_t exec_engine_step(exec_engine_t *eng);

/* 停止执行 */
void exec_engine_halt(exec_engine_t *eng);

/* 处理异常 */
rosetta_status_t exec_engine_handle_exception(exec_engine_t *eng,
                                              uint32_t exception_type);

#endif /* AARCH64_EMU_EXEC_H */
