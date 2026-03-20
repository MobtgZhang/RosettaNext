#include "Aarch64Emu/Backend.h"
#include "Aarch64Emu/CpuState.h"
#include "Aarch64Emu/Log.h"

/*
 * AArch64 宿主机后端代码生成器
 *
 * 用于在非 Apple 的 AArch64 机器上运行（如 Linux ARM 服务器）。
 * 由于 guest 和 host 都是 AArch64，很多指令可以直接透传，
 * 但 Apple 专有指令（PAC、AMX）需要软件模拟。
 *
 * 寄存器映射:
 *   X19 = cpu_state_t* (被调用者保存)
 *   X0-X7   = 临时寄存器 / 函数参数
 *   X8-X17  = 临时寄存器
 *   X20-X28 = 可用于固定映射 guest 寄存器
 */

#define CPU_REG  19   /* X19 保存 cpu_state_t* */

/* AArch64 指令编码辅助 */

static uint32_t encode_addi(int rd, int rn, uint32_t imm12, bool is64)
{
    uint32_t sf = is64 ? (1U << 31) : 0;
    return sf | (0x11U << 24) | ((imm12 & 0xFFF) << 10) |
           ((rn & 0x1F) << 5) | (rd & 0x1F);
}

static uint32_t encode_subi(int rd, int rn, uint32_t imm12, bool is64)
{
    uint32_t sf = is64 ? (1U << 31) : 0;
    return sf | (0x51U << 24) | ((imm12 & 0xFFF) << 10) |
           ((rn & 0x1F) << 5) | (rd & 0x1F);
}

static uint32_t encode_movz(int rd, uint16_t imm16, int hw, bool is64)
{
    uint32_t sf = is64 ? (1U << 31) : 0;
    return sf | (0xA5U << 23) | ((hw & 3) << 21) |
           ((uint32_t)imm16 << 5) | (rd & 0x1F);
}

static uint32_t encode_movk(int rd, uint16_t imm16, int hw, bool is64)
{
    uint32_t sf = is64 ? (1U << 31) : 0;
    return sf | (0xE5U << 23) | ((hw & 3) << 21) |
           ((uint32_t)imm16 << 5) | (rd & 0x1F);
}

static uint32_t encode_ldr_offset(int rt, int rn, int32_t offset)
{
    uint32_t uoff = (uint32_t)(offset / 8) & 0xFFF;
    return (3U << 30) | (0x39U << 24) | (1U << 22) |
           (uoff << 10) | ((rn & 0x1F) << 5) | (rt & 0x1F);
}

static uint32_t encode_str_offset(int rt, int rn, int32_t offset)
{
    uint32_t uoff = (uint32_t)(offset / 8) & 0xFFF;
    return (3U << 30) | (0x39U << 24) | (0U << 22) |
           (uoff << 10) | ((rn & 0x1F) << 5) | (rt & 0x1F);
}

static uint32_t encode_add_reg(int rd, int rn, int rm, bool is64)
{
    uint32_t sf = is64 ? (1U << 31) : 0;
    return sf | (0x0BU << 24) | ((rm & 0x1F) << 16) |
           ((rn & 0x1F) << 5) | (rd & 0x1F);
}

static uint32_t encode_sub_reg(int rd, int rn, int rm, bool is64)
{
    uint32_t sf = is64 ? (1U << 31) : 0;
    return sf | (0x4BU << 24) | ((rm & 0x1F) << 16) |
           ((rn & 0x1F) << 5) | (rd & 0x1F);
}

static uint32_t encode_ret(void)
{
    return 0xD65F03C0;  /* RET X30 */
}

static uint32_t encode_nop(void)
{
    return 0xD503201F;
}

/* STP X29, X30, [SP, #imm]! */
static uint32_t encode_stp_pre(int rt1, int rt2, int rn, int32_t imm)
{
    uint32_t simm7 = (uint32_t)(imm / 8) & 0x7F;
    return (2U << 30) | (0x29U << 24) | (3U << 23) |
           (simm7 << 15) | ((rt2 & 0x1F) << 10) |
           ((rn & 0x1F) << 5) | (rt1 & 0x1F);
}

/* LDP X29, X30, [SP], #imm */
static uint32_t encode_ldp_post(int rt1, int rt2, int rn, int32_t imm)
{
    uint32_t simm7 = (uint32_t)(imm / 8) & 0x7F;
    return (2U << 30) | (0x29U << 24) | (1U << 23) | (1U << 22) |
           (simm7 << 15) | ((rt2 & 0x1F) << 10) |
           ((rn & 0x1F) << 5) | (rt1 & 0x1F);
}

static int alloc_temp_reg(int temp_id)
{
    static const int temp_regs[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
    return temp_regs[temp_id % 12];
}

static rosetta_status_t aarch64_init(void *ctx) { (void)ctx; return ROSETTA_OK; }
static void aarch64_destroy(void *ctx) { (void)ctx; }

static rosetta_status_t aarch64_emit_prologue(void *ctx, code_buffer_t *cb)
{
    (void)ctx;
    /* STP X29, X30, [SP, #-32]! */
    code_buffer_emit32(cb, encode_stp_pre(29, 30, 31, -32));
    /* STP X19, X20, [SP, #16] */
    code_buffer_emit32(cb, 0xA9014FF3);
    /* MOV X19, X0 (cpu_state_t*) */
    code_buffer_emit32(cb, encode_add_reg(CPU_REG, 0, 31, true) | (0x1FU << 16));
    return ROSETTA_OK;
}

static rosetta_status_t aarch64_emit_epilogue(void *ctx, code_buffer_t *cb)
{
    (void)ctx;
    /* LDP X19, X20, [SP, #16] */
    code_buffer_emit32(cb, 0xA9414FF3);
    /* LDP X29, X30, [SP], #32 */
    code_buffer_emit32(cb, encode_ldp_post(29, 30, 31, 32));
    /* RET */
    code_buffer_emit32(cb, encode_ret());
    return ROSETTA_OK;
}

static rosetta_status_t aarch64_compile(void *ctx, const ir_block_t *blk,
                                        code_buffer_t *cb, void *helper_fn)
{
    (void)ctx;
    (void)helper_fn;

    for (uint32_t i = 0; i < blk->num_ops; i++) {
        const ir_op_t *op = &blk->ops[i];

        switch (op->opcode) {
        case IR_NOP:
            code_buffer_emit32(cb, encode_nop());
            break;

        case IR_READ_CPU: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            uint32_t offset = op->src1.cpu_offset;
            code_buffer_emit32(cb, encode_ldr_offset(dst, CPU_REG, (int32_t)offset));
            break;
        }

        case IR_WRITE_CPU: {
            uint32_t offset = op->dst.cpu_offset;
            if (op->src1.type == IR_OPERAND_IMM) {
                int tmp = alloc_temp_reg(0);
                uint64_t val = (uint64_t)op->src1.imm;
                code_buffer_emit32(cb, encode_movz(tmp, (uint16_t)val, 0, true));
                if (val > 0xFFFF)
                    code_buffer_emit32(cb, encode_movk(tmp, (uint16_t)(val >> 16), 1, true));
                if (val > 0xFFFFFFFF)
                    code_buffer_emit32(cb, encode_movk(tmp, (uint16_t)(val >> 32), 2, true));
                if (val > 0xFFFFFFFFFFFFULL)
                    code_buffer_emit32(cb, encode_movk(tmp, (uint16_t)(val >> 48), 3, true));
                code_buffer_emit32(cb, encode_str_offset(tmp, CPU_REG, (int32_t)offset));
            } else {
                int src = alloc_temp_reg(op->src1.temp_id);
                code_buffer_emit32(cb, encode_str_offset(src, CPU_REG, (int32_t)offset));
            }
            break;
        }

        case IR_MOVI: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            uint64_t val = (uint64_t)op->src1.imm;
            code_buffer_emit32(cb, encode_movz(dst, (uint16_t)val, 0, true));
            if (val > 0xFFFF)
                code_buffer_emit32(cb, encode_movk(dst, (uint16_t)(val >> 16), 1, true));
            if (val > 0xFFFFFFFF)
                code_buffer_emit32(cb, encode_movk(dst, (uint16_t)(val >> 32), 2, true));
            if (val > 0xFFFFFFFFFFFFULL)
                code_buffer_emit32(cb, encode_movk(dst, (uint16_t)(val >> 48), 3, true));
            break;
        }

        case IR_ADD: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            int s2 = alloc_temp_reg(op->src2.temp_id);
            bool w = (op->width == 64);
            code_buffer_emit32(cb, encode_add_reg(dst, s1, s2, w));
            break;
        }

        case IR_ADDI: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            uint32_t imm = (uint32_t)(op->src2.imm & 0xFFF);
            bool w = (op->width == 64);
            code_buffer_emit32(cb, encode_addi(dst, s1, imm, w));
            break;
        }

        case IR_SUB: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            int s2 = alloc_temp_reg(op->src2.temp_id);
            bool w = (op->width == 64);
            code_buffer_emit32(cb, encode_sub_reg(dst, s1, s2, w));
            break;
        }

        case IR_SUBI: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            uint32_t imm = (uint32_t)(op->src2.imm & 0xFFF);
            bool w = (op->width == 64);
            code_buffer_emit32(cb, encode_subi(dst, s1, imm, w));
            break;
        }

        case IR_EXIT:
        case IR_LABEL:
            break;

        default:
            code_buffer_emit32(cb, encode_nop());
            break;
        }
    }

    return ROSETTA_OK;
}

const backend_ops_t backend_aarch64_ops = {
    .name           = "AArch64 (non-Apple host)",
    .arch           = ARCH_AARCH64,
    .init           = aarch64_init,
    .destroy        = aarch64_destroy,
    .compile        = aarch64_compile,
    .emit_prologue  = aarch64_emit_prologue,
    .emit_epilogue  = aarch64_emit_epilogue,
};
