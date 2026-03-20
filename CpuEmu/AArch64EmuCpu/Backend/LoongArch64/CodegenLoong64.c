#include "Aarch64Emu/Backend.h"
#include "Aarch64Emu/CpuState.h"
#include "Aarch64Emu/Log.h"

/*
 * LoongArch64 后端代码生成器
 *
 * LoongArch64 是龙芯自主指令集，具有以下特点：
 *   - 32 个通用寄存器 (r0-r31), r0 = 0
 *   - 固定 32-bit 指令编码
 *   - 类 RISC 架构，三操作数
 *
 * 寄存器映射:
 *   $s0 (r23) = cpu_state_t*
 *   $a0-$a7   = 参数/临时
 *   $t0-$t8   = 临时寄存器
 */

#define CPU_REG  23   /* $s0 */

/*
 * LoongArch64 指令编码
 * 参考: LoongArch Reference Manual Volume 1
 */

/* ADD.D rd, rj, rk */
static uint32_t la64_add_d(int rd, int rj, int rk)
{
    return (0x00108U << 15) | ((rk & 0x1F) << 10) |
           ((rj & 0x1F) << 5) | (rd & 0x1F);
}

/* SUB.D rd, rj, rk */
static uint32_t la64_sub_d(int rd, int rj, int rk)
{
    return (0x00118U << 15) | ((rk & 0x1F) << 10) |
           ((rj & 0x1F) << 5) | (rd & 0x1F);
}

/* ADDI.D rd, rj, si12 */
static uint32_t la64_addi_d(int rd, int rj, int32_t si12)
{
    return (0x00BU << 22) | (((uint32_t)si12 & 0xFFF) << 10) |
           ((rj & 0x1F) << 5) | (rd & 0x1F);
}

/* LD.D rd, rj, si12 */
static uint32_t la64_ld_d(int rd, int rj, int32_t si12)
{
    return (0x0A3U << 22) | (((uint32_t)si12 & 0xFFF) << 10) |
           ((rj & 0x1F) << 5) | (rd & 0x1F);
}

/* ST.D rd, rj, si12 */
static uint32_t la64_st_d(int rd, int rj, int32_t si12)
{
    return (0x0A7U << 22) | (((uint32_t)si12 & 0xFFF) << 10) |
           ((rj & 0x1F) << 5) | (rd & 0x1F);
}

/* LU12I.W rd, si20 */
static uint32_t la64_lu12i_w(int rd, int32_t si20)
{
    return (0x00AU << 25) | (((uint32_t)si20 & 0xFFFFF) << 5) | (rd & 0x1F);
}

/* ORI rd, rj, ui12 */
static uint32_t la64_ori(int rd, int rj, uint32_t ui12)
{
    return (0x00EU << 22) | ((ui12 & 0xFFF) << 10) |
           ((rj & 0x1F) << 5) | (rd & 0x1F);
}

/* OR rd, rj, rk (MOV rd, rj when rk=$r0) */
static uint32_t la64_or(int rd, int rj, int rk)
{
    return (0x00150U << 15) | ((rk & 0x1F) << 10) |
           ((rj & 0x1F) << 5) | (rd & 0x1F);
}

/* JIRL rd, rj, offs16 (RET = JIRL $r0, $r1, 0) */
static uint32_t la64_jirl(int rd, int rj, int32_t offs16)
{
    return (0x13U << 26) | (((uint32_t)(offs16 >> 2) & 0xFFFF) << 10) |
           ((rj & 0x1F) << 5) | (rd & 0x1F);
}

static int alloc_temp_reg(int temp_id)
{
    /* $t0-$t8 = r12-r20 */
    return 12 + (temp_id % 9);
}

static rosetta_status_t loong64_init(void *ctx) { (void)ctx; return ROSETTA_OK; }
static void loong64_destroy(void *ctx) { (void)ctx; }

static rosetta_status_t loong64_emit_prologue(void *ctx, code_buffer_t *cb)
{
    (void)ctx;
    /* ADDI.D $sp, $sp, -32 */
    code_buffer_emit32(cb, la64_addi_d(3, 3, -32));
    /* ST.D $ra, $sp, 24 */
    code_buffer_emit32(cb, la64_st_d(1, 3, 24));
    /* ST.D $s0, $sp, 16 */
    code_buffer_emit32(cb, la64_st_d(CPU_REG, 3, 16));
    /* OR $s0, $a0, $r0 (MOV cpu_state* to $s0) */
    code_buffer_emit32(cb, la64_or(CPU_REG, 4, 0));
    return ROSETTA_OK;
}

static rosetta_status_t loong64_emit_epilogue(void *ctx, code_buffer_t *cb)
{
    (void)ctx;
    /* LD.D $s0, $sp, 16 */
    code_buffer_emit32(cb, la64_ld_d(CPU_REG, 3, 16));
    /* LD.D $ra, $sp, 24 */
    code_buffer_emit32(cb, la64_ld_d(1, 3, 24));
    /* ADDI.D $sp, $sp, 32 */
    code_buffer_emit32(cb, la64_addi_d(3, 3, 32));
    /* JIRL $r0, $ra, 0 (RET) */
    code_buffer_emit32(cb, la64_jirl(0, 1, 0));
    return ROSETTA_OK;
}

static rosetta_status_t loong64_compile(void *ctx, const ir_block_t *blk,
                                        code_buffer_t *cb, void *helper_fn)
{
    (void)ctx;
    (void)helper_fn;

    for (uint32_t i = 0; i < blk->num_ops; i++) {
        const ir_op_t *op = &blk->ops[i];

        switch (op->opcode) {
        case IR_NOP:
            code_buffer_emit32(cb, la64_or(0, 0, 0));
            break;

        case IR_READ_CPU: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int32_t offset = (int32_t)op->src1.cpu_offset;
            if (offset >= -2048 && offset < 2048) {
                code_buffer_emit32(cb, la64_ld_d(dst, CPU_REG, offset));
            } else {
                int tmp = alloc_temp_reg(100);
                code_buffer_emit32(cb, la64_lu12i_w(tmp, offset >> 12));
                code_buffer_emit32(cb, la64_ori(tmp, tmp, (uint32_t)(offset & 0xFFF)));
                code_buffer_emit32(cb, la64_add_d(tmp, CPU_REG, tmp));
                code_buffer_emit32(cb, la64_ld_d(dst, tmp, 0));
            }
            break;
        }

        case IR_WRITE_CPU: {
            int32_t offset = (int32_t)op->dst.cpu_offset;
            int src;
            if (op->src1.type == IR_OPERAND_IMM) {
                src = alloc_temp_reg(100);
                uint64_t val = (uint64_t)op->src1.imm;
                code_buffer_emit32(cb, la64_lu12i_w(src, (int32_t)(val >> 12)));
                code_buffer_emit32(cb, la64_ori(src, src, (uint32_t)(val & 0xFFF)));
            } else {
                src = alloc_temp_reg(op->src1.temp_id);
            }
            if (offset >= -2048 && offset < 2048) {
                code_buffer_emit32(cb, la64_st_d(src, CPU_REG, offset));
            } else {
                int tmp = alloc_temp_reg(101);
                code_buffer_emit32(cb, la64_lu12i_w(tmp, offset >> 12));
                code_buffer_emit32(cb, la64_ori(tmp, tmp, (uint32_t)(offset & 0xFFF)));
                code_buffer_emit32(cb, la64_add_d(tmp, CPU_REG, tmp));
                code_buffer_emit32(cb, la64_st_d(src, tmp, 0));
            }
            break;
        }

        case IR_ADD: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            int s2 = alloc_temp_reg(op->src2.temp_id);
            code_buffer_emit32(cb, la64_add_d(dst, s1, s2));
            break;
        }

        case IR_ADDI: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            int32_t imm = (int32_t)op->src2.imm;
            code_buffer_emit32(cb, la64_addi_d(dst, s1, imm));
            break;
        }

        case IR_SUB: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            int s2 = alloc_temp_reg(op->src2.temp_id);
            code_buffer_emit32(cb, la64_sub_d(dst, s1, s2));
            break;
        }

        case IR_EXIT:
        case IR_LABEL:
            break;

        default:
            code_buffer_emit32(cb, la64_or(0, 0, 0));
            break;
        }
    }

    return ROSETTA_OK;
}

const backend_ops_t backend_loong64_ops = {
    .name           = "LoongArch64",
    .arch           = ARCH_LOONG64,
    .init           = loong64_init,
    .destroy        = loong64_destroy,
    .compile        = loong64_compile,
    .emit_prologue  = loong64_emit_prologue,
    .emit_epilogue  = loong64_emit_epilogue,
};
