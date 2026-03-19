#ifndef ROSETTA_EXEC_H
#define ROSETTA_EXEC_H

#include "types.h"
#include "cpu_state.h"
#include "memory.h"
#include "tcache.h"
#include "backend.h"
#include "device.h"

/*
 * 执行引擎
 *
 * 核心执行循环：fetch -> decode -> translate -> cache -> execute
 */

typedef enum {
    EXEC_RUNNING,
    EXEC_HALTED,
    EXEC_EXCEPTION,
    EXEC_BREAKPOINT,
    EXEC_EXIT,
} exec_state_t;

typedef struct exec_engine {
    cpu_state_t      *cpu;
    guest_memory_t   *mem;
    tcache_t          tcache;
    backend_t         backend;
    device_manager_t *devices;

    exec_state_t      state;
    uint64_t          max_insns;   /* 0 = 无限制 */
    bool              single_step;
} exec_engine_t;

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

#endif /* ROSETTA_EXEC_H */
