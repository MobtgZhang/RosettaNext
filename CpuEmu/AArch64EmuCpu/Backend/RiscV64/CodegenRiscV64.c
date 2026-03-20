#include "Aarch64Emu/Backend.h"
#include "Aarch64Emu/CpuState.h"
#include "Aarch64Emu/Log.h"

/*
 * RISC-V 64 后端代码生成器
 *
 * RISC-V 特点：
 *   - 32 个通用寄存器 (x0=zero, x1=ra, x2=sp ...)
 *   - 基本指令集 RV64I + M(乘除) + A(原子) 扩展
 *   - 32-bit 固定指令 + 16-bit 压缩指令(C 扩展)
 *
 * 寄存器映射:
 *   s0 (x8)  = cpu_state_t*
 *   a0-a7    = 参数/临时
 *   t0-t6    = 临时寄存器
 */

#define CPU_REG  8   /* s0/fp (x8) */

/* RISC-V 指令编码 */

/* R-type: funct7[31:25] rs2[24:20] rs1[19:15] funct3[14:12] rd[11:7] opcode[6:0] */
static uint32_t rv_r_type(uint32_t funct7, int rs2, int rs1, uint32_t funct3, int rd, uint32_t opcode)
{
    return (funct7 << 25) | ((rs2 & 0x1F) << 20) | ((rs1 & 0x1F) << 15) |
           (funct3 << 12) | ((rd & 0x1F) << 7) | opcode;
}

/* I-type: imm[31:20] rs1[19:15] funct3[14:12] rd[11:7] opcode[6:0] */
static uint32_t rv_i_type(int32_t imm12, int rs1, uint32_t funct3, int rd, uint32_t opcode)
{
    return (((uint32_t)imm12 & 0xFFF) << 20) | ((rs1 & 0x1F) << 15) |
           (funct3 << 12) | ((rd & 0x1F) << 7) | opcode;
}

/* S-type: imm[11:5]|rs2|rs1|funct3|imm[4:0]|opcode */
static uint32_t rv_s_type(int32_t imm12, int rs2, int rs1, uint32_t funct3, uint32_t opcode)
{
    uint32_t imm = (uint32_t)imm12;
    return ((imm >> 5) << 25) | ((rs2 & 0x1F) << 20) | ((rs1 & 0x1F) << 15) |
           (funct3 << 12) | ((imm & 0x1F) << 7) | opcode;
}

/* U-type: imm[31:12] rd[11:7] opcode[6:0] */
static uint32_t rv_u_type(int32_t imm20, int rd, uint32_t opcode)
{
    return (((uint32_t)imm20 & 0xFFFFF) << 12) | ((rd & 0x1F) << 7) | opcode;
}

/* 常用指令编码 */
static uint32_t rv_add(int rd, int rs1, int rs2)  { return rv_r_type(0, rs2, rs1, 0, rd, 0x33); }
static uint32_t rv_sub(int rd, int rs1, int rs2)  { return rv_r_type(0x20, rs2, rs1, 0, rd, 0x33); }
static uint32_t rv_addi(int rd, int rs1, int32_t imm) { return rv_i_type(imm, rs1, 0, rd, 0x13); }
static uint32_t rv_and(int rd, int rs1, int rs2)  { return rv_r_type(0, rs2, rs1, 7, rd, 0x33); }
static uint32_t rv_or(int rd, int rs1, int rs2)   { return rv_r_type(0, rs2, rs1, 6, rd, 0x33); }
static uint32_t rv_xor(int rd, int rs1, int rs2)  { return rv_r_type(0, rs2, rs1, 4, rd, 0x33); }
static uint32_t rv_ld(int rd, int rs1, int32_t imm)   { return rv_i_type(imm, rs1, 3, rd, 0x03); }
static uint32_t rv_sd(int rs2, int rs1, int32_t imm)  { return rv_s_type(imm, rs2, rs1, 3, 0x23); }
static uint32_t rv_lui(int rd, int32_t imm20)     { return rv_u_type(imm20, rd, 0x37); }
static uint32_t rv_addiw(int rd, int rs1, int32_t imm) { return rv_i_type(imm, rs1, 0, rd, 0x1B); }
static uint32_t rv_jalr(int rd, int rs1, int32_t imm) { return rv_i_type(imm, rs1, 0, rd, 0x67); }

/* NOP = ADDI x0, x0, 0 */
static uint32_t rv_nop(void) { return rv_addi(0, 0, 0); }
/* RET = JALR x0, x1, 0 */
static uint32_t rv_ret(void) { return rv_jalr(0, 1, 0); }
/* MV rd, rs = ADDI rd, rs, 0 */
static uint32_t rv_mv(int rd, int rs) { return rv_addi(rd, rs, 0); }

static int alloc_temp_reg(int temp_id)
{
    /* t0-t6 = x5-x7, x28-x31 */
    static const int temp_regs[] = { 5, 6, 7, 28, 29, 30, 31, 10, 11, 12 };
    return temp_regs[temp_id % 10];
}

static rosetta_status_t riscv64_init(void *ctx) { (void)ctx; return ROSETTA_OK; }
static void riscv64_destroy(void *ctx) { (void)ctx; }

static rosetta_status_t riscv64_emit_prologue(void *ctx, code_buffer_t *cb)
{
    (void)ctx;
    /* ADDI sp, sp, -32 */
    code_buffer_emit32(cb, rv_addi(2, 2, -32));
    /* SD ra, 24(sp) */
    code_buffer_emit32(cb, rv_sd(1, 2, 24));
    /* SD s0, 16(sp) */
    code_buffer_emit32(cb, rv_sd(CPU_REG, 2, 16));
    /* SD s1, 8(sp) */
    code_buffer_emit32(cb, rv_sd(9, 2, 8));
    /* MV s0, a0 (cpu_state_t*) */
    code_buffer_emit32(cb, rv_mv(CPU_REG, 10));
    return ROSETTA_OK;
}

static rosetta_status_t riscv64_emit_epilogue(void *ctx, code_buffer_t *cb)
{
    (void)ctx;
    /* LD s1, 8(sp) */
    code_buffer_emit32(cb, rv_ld(9, 2, 8));
    /* LD s0, 16(sp) */
    code_buffer_emit32(cb, rv_ld(CPU_REG, 2, 16));
    /* LD ra, 24(sp) */
    code_buffer_emit32(cb, rv_ld(1, 2, 24));
    /* ADDI sp, sp, 32 */
    code_buffer_emit32(cb, rv_addi(2, 2, 32));
    /* RET */
    code_buffer_emit32(cb, rv_ret());
    return ROSETTA_OK;
}

static rosetta_status_t riscv64_compile(void *ctx, const ir_block_t *blk,
                                        code_buffer_t *cb, void *helper_fn)
{
    (void)ctx;
    (void)helper_fn;

    for (uint32_t i = 0; i < blk->num_ops; i++) {
        const ir_op_t *op = &blk->ops[i];

        switch (op->opcode) {
        case IR_NOP:
            code_buffer_emit32(cb, rv_nop());
            break;

        case IR_READ_CPU: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int32_t offset = (int32_t)op->src1.cpu_offset;
            if (offset >= -2048 && offset < 2048) {
                code_buffer_emit32(cb, rv_ld(dst, CPU_REG, offset));
            } else {
                int tmp = alloc_temp_reg(100);
                code_buffer_emit32(cb, rv_lui(tmp, (offset + 0x800) >> 12));
                code_buffer_emit32(cb, rv_addi(tmp, tmp, offset & 0xFFF));
                code_buffer_emit32(cb, rv_add(tmp, CPU_REG, tmp));
                code_buffer_emit32(cb, rv_ld(dst, tmp, 0));
            }
            break;
        }

        case IR_WRITE_CPU: {
            int32_t offset = (int32_t)op->dst.cpu_offset;
            int src;
            if (op->src1.type == IR_OPERAND_IMM) {
                src = alloc_temp_reg(100);
                int64_t val = op->src1.imm;
                code_buffer_emit32(cb, rv_lui(src, (int32_t)((val + 0x800) >> 12)));
                code_buffer_emit32(cb, rv_addi(src, src, (int32_t)(val & 0xFFF)));
            } else {
                src = alloc_temp_reg(op->src1.temp_id);
            }
            if (offset >= -2048 && offset < 2048) {
                code_buffer_emit32(cb, rv_sd(src, CPU_REG, offset));
            } else {
                int tmp = alloc_temp_reg(101);
                code_buffer_emit32(cb, rv_lui(tmp, (offset + 0x800) >> 12));
                code_buffer_emit32(cb, rv_addi(tmp, tmp, offset & 0xFFF));
                code_buffer_emit32(cb, rv_add(tmp, CPU_REG, tmp));
                code_buffer_emit32(cb, rv_sd(src, tmp, 0));
            }
            break;
        }

        case IR_MOVI: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int64_t val = op->src1.imm;
            code_buffer_emit32(cb, rv_lui(dst, (int32_t)((val + 0x800) >> 12)));
            code_buffer_emit32(cb, rv_addi(dst, dst, (int32_t)(val & 0xFFF)));
            break;
        }

        case IR_ADD: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            int s2 = alloc_temp_reg(op->src2.temp_id);
            code_buffer_emit32(cb, rv_add(dst, s1, s2));
            break;
        }

        case IR_ADDI: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            code_buffer_emit32(cb, rv_addi(dst, s1, (int32_t)op->src2.imm));
            break;
        }

        case IR_SUB: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            int s2 = alloc_temp_reg(op->src2.temp_id);
            code_buffer_emit32(cb, rv_sub(dst, s1, s2));
            break;
        }

        case IR_AND: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            int s2 = alloc_temp_reg(op->src2.temp_id);
            code_buffer_emit32(cb, rv_and(dst, s1, s2));
            break;
        }

        case IR_OR: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            int s2 = alloc_temp_reg(op->src2.temp_id);
            code_buffer_emit32(cb, rv_or(dst, s1, s2));
            break;
        }

        case IR_XOR: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int s1 = alloc_temp_reg(op->src1.temp_id);
            int s2 = alloc_temp_reg(op->src2.temp_id);
            code_buffer_emit32(cb, rv_xor(dst, s1, s2));
            break;
        }

        case IR_EXIT:
        case IR_LABEL:
            break;

        default:
            code_buffer_emit32(cb, rv_nop());
            break;
        }
    }

    /* suppress unused warnings */
    (void)rv_addiw;

    return ROSETTA_OK;
}

const backend_ops_t backend_riscv64_ops = {
    .name           = "RISC-V 64",
    .arch           = ARCH_RISCV64,
    .init           = riscv64_init,
    .destroy        = riscv64_destroy,
    .compile        = riscv64_compile,
    .emit_prologue  = riscv64_emit_prologue,
    .emit_epilogue  = riscv64_emit_epilogue,
};
