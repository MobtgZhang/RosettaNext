#ifndef AARCH64_EMU_TRANSLATOR_H
#define AARCH64_EMU_TRANSLATOR_H

#include "Aarch64Emu/Types.h"
#include "Aarch64Emu/Decoder.h"
#include "Aarch64Emu/Ir.h"
#include "Aarch64Emu/CpuState.h"

/*
 * 前端翻译器：将 AArch64 指令序列翻译为 IR 基本块
 */

#define MAX_BLOCK_INSNS  256

typedef struct translator {
    cpu_state_t  *cpu;
    ir_block_t   *ir_blk;
    guest_addr_t  pc;
    uint32_t      insn_count;
    bool          block_end;
} translator_t;

void translator_init(translator_t *trans, cpu_state_t *cpu, ir_block_t *blk);

/*
 * 翻译从 guest_pc 开始的一个基本块。
 * 通过 read_fn 回调读取 guest 内存。
 * 翻译结果写入 trans->ir_blk。
 */
typedef uint32_t (*guest_read32_fn)(guest_addr_t addr, void *opaque);

rosetta_status_t translator_translate_block(translator_t *trans,
                                            guest_addr_t guest_pc,
                                            guest_read32_fn read_fn,
                                            void *opaque);

#endif /* AARCH64_EMU_TRANSLATOR_H */
