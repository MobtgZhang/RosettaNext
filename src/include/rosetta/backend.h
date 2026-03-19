#ifndef ROSETTA_BACKEND_H
#define ROSETTA_BACKEND_H

#include "types.h"
#include "ir.h"

/*
 * 后端代码生成接口
 *
 * 每个宿主机架构实现此接口，将 IR 翻译为本地机器码。
 */

/* 代码发射缓冲区 */
typedef struct code_buffer {
    uint8_t *data;
    size_t   capacity;
    size_t   offset;
} code_buffer_t;

void code_buffer_init(code_buffer_t *cb, uint8_t *data, size_t capacity);
void code_buffer_emit8(code_buffer_t *cb, uint8_t val);
void code_buffer_emit16(code_buffer_t *cb, uint16_t val);
void code_buffer_emit32(code_buffer_t *cb, uint32_t val);
void code_buffer_emit64(code_buffer_t *cb, uint64_t val);
void code_buffer_emit_bytes(code_buffer_t *cb, const void *data, size_t len);
size_t code_buffer_size(const code_buffer_t *cb);

/* 后端虚函数表 */
typedef struct backend_ops {
    const char *name;
    host_arch_t arch;

    rosetta_status_t (*init)(void *ctx);
    void (*destroy)(void *ctx);

    /*
     * 将 IR 基本块编译为宿主机代码。
     * 生成的代码写入 cb，调用约定为：
     *   void generated_code(cpu_state_t *cpu_state)
     */
    rosetta_status_t (*compile)(void *ctx, const ir_block_t *blk,
                                code_buffer_t *cb);

    /* 生成进入/退出翻译代码的序言/尾声 */
    rosetta_status_t (*emit_prologue)(void *ctx, code_buffer_t *cb);
    rosetta_status_t (*emit_epilogue)(void *ctx, code_buffer_t *cb);
} backend_ops_t;

typedef struct backend {
    const backend_ops_t *ops;
    void                *ctx;
} backend_t;

/* 创建当前架构的后端 */
rosetta_status_t backend_create(backend_t *be);
void             backend_destroy(backend_t *be);
rosetta_status_t backend_compile(backend_t *be, const ir_block_t *blk,
                                 code_buffer_t *cb);

/* 各架构后端注册 */
extern const backend_ops_t backend_x86_64_ops;
extern const backend_ops_t backend_aarch64_ops;
extern const backend_ops_t backend_loong64_ops;
extern const backend_ops_t backend_riscv64_ops;

#endif /* ROSETTA_BACKEND_H */
