#include "Aarch64Emu/Backend.h"
#include "Aarch64Emu/CpuState.h"
#include "Aarch64Emu/Log.h"

/*
 * x86-64 后端代码生成器
 *
 * 寄存器映射:
 *   RBP = cpu_state_t* (第一个参数, 函数入口从 RDI 传入后存到 RBP)
 *   RAX, RCX, RDX, RSI, R8-R11 = 临时寄存器
 *   RBX, R12-R15 = 被调用者保存 (如需使用需在 prologue 中保存)
 *
 * 调用约定: System V AMD64 ABI
 *   void generated_code(cpu_state_t *cpu)  => RDI = cpu
 */

/* x86-64 寄存器编码 */
enum x86_reg {
    X86_RAX = 0, X86_RCX = 1, X86_RDX = 2, X86_RBX = 3,
    X86_RSP = 4, X86_RBP = 5, X86_RSI = 6, X86_RDI = 7,
    X86_R8  = 8, X86_R9  = 9, X86_R10 = 10, X86_R11 = 11,
    X86_R12 = 12, X86_R13 = 13, X86_R14 = 14, X86_R15 = 15,
};

#define CPU_REG  X86_RBP

/* REX 前缀 */
static void emit_rex(code_buffer_t *cb, bool w, int reg, int rm)
{
    uint8_t rex = 0x40;
    if (w)       rex |= 0x08;
    if (reg > 7) rex |= 0x04;
    if (rm > 7)  rex |= 0x01;
    code_buffer_emit8(cb, rex);
}

/* ModRM 字节 */
static void emit_modrm(code_buffer_t *cb, uint8_t mod, int reg, int rm)
{
    code_buffer_emit8(cb, (mod << 6) | ((reg & 7) << 3) | (rm & 7));
}

/* MOV reg, [base + disp32] */
static void emit_load_cpu_field(code_buffer_t *cb, int dst_reg, uint32_t offset)
{
    emit_rex(cb, true, dst_reg, CPU_REG);
    code_buffer_emit8(cb, 0x8B);
    emit_modrm(cb, 2, dst_reg, CPU_REG);
    code_buffer_emit32(cb, offset);
}

/* MOV [base + disp32], reg */
static void emit_store_cpu_field(code_buffer_t *cb, uint32_t offset, int src_reg)
{
    emit_rex(cb, true, src_reg, CPU_REG);
    code_buffer_emit8(cb, 0x89);
    emit_modrm(cb, 2, src_reg, CPU_REG);
    code_buffer_emit32(cb, offset);
}

/* MOV reg, imm64 */
static void emit_mov_imm64(code_buffer_t *cb, int reg, uint64_t val)
{
    emit_rex(cb, true, 0, reg);
    code_buffer_emit8(cb, 0xB8 + (reg & 7));
    code_buffer_emit64(cb, val);
}

/* ADD reg, reg */
static void emit_add_rr(code_buffer_t *cb, int dst, int src)
{
    emit_rex(cb, true, src, dst);
    code_buffer_emit8(cb, 0x01);
    emit_modrm(cb, 3, src, dst);
}

/* SUB reg, reg */
static void emit_sub_rr(code_buffer_t *cb, int dst, int src)
{
    emit_rex(cb, true, src, dst);
    code_buffer_emit8(cb, 0x29);
    emit_modrm(cb, 3, src, dst);
}

static rosetta_status_t x86_64_init(void *ctx)
{
    (void)ctx;
    return ROSETTA_OK;
}

static void x86_64_destroy(void *ctx)
{
    (void)ctx;
}

/*
 * 序言: 保存被调用者保存的寄存器, 将 cpu_state_t* 存入 RBP
 */
static rosetta_status_t x86_64_emit_prologue(void *ctx, code_buffer_t *cb)
{
    (void)ctx;

    /* push rbp */
    code_buffer_emit8(cb, 0x55);
    /* push rbx */
    code_buffer_emit8(cb, 0x53);
    /* push r12 */
    code_buffer_emit8(cb, 0x41); code_buffer_emit8(cb, 0x54);
    /* push r13 */
    code_buffer_emit8(cb, 0x41); code_buffer_emit8(cb, 0x55);

    /* mov rbp, rdi  (cpu_state_t*) */
    emit_rex(cb, true, X86_RDI, X86_RBP);
    code_buffer_emit8(cb, 0x89);
    emit_modrm(cb, 3, X86_RDI, X86_RBP);

    return ROSETTA_OK;
}

/*
 * 尾声: 恢复寄存器并返回
 */
static rosetta_status_t x86_64_emit_epilogue(void *ctx, code_buffer_t *cb)
{
    (void)ctx;

    /* pop r13 */
    code_buffer_emit8(cb, 0x41); code_buffer_emit8(cb, 0x5D);
    /* pop r12 */
    code_buffer_emit8(cb, 0x41); code_buffer_emit8(cb, 0x5C);
    /* pop rbx */
    code_buffer_emit8(cb, 0x5B);
    /* pop rbp */
    code_buffer_emit8(cb, 0x5D);
    /* ret */
    code_buffer_emit8(cb, 0xC3);

    return ROSETTA_OK;
}

static int alloc_temp_reg(int temp_id)
{
    /*
     * 简单临时寄存器分配:
     * 轮转使用 RAX, RCX, RDX, RSI, R8-R11
     */
    static const int temp_regs[] = {
        X86_RAX, X86_RCX, X86_RDX, X86_RSI,
        X86_R8, X86_R9, X86_R10, X86_R11
    };
    return temp_regs[temp_id % 8];
}

/* 调用 helper_fn(cpu, opcode, arg1, arg2)：RDI=cpu, ESI=opcode, EDX=arg1, ECX=arg2 */
static void emit_helper_call(code_buffer_t *cb, void *helper_fn,
                             uint64_t opcode, uint64_t arg1, uint64_t arg2)
{
    /* 保存调用者保存寄存器，避免破坏后续 IR 使用的 temp */
    code_buffer_emit8(cb, 0x50);   /* push rax */
    code_buffer_emit8(cb, 0x51);   /* push rcx */
    code_buffer_emit8(cb, 0x52);   /* push rdx */
    code_buffer_emit8(cb, 0x56);   /* push rsi */
    /* RDI = RBP (cpu) */
    emit_rex(cb, true, X86_RDI, X86_RBP);
    code_buffer_emit8(cb, 0x89);
    emit_modrm(cb, 3, X86_RBP, X86_RDI);
    /* ESI = opcode, EDX = arg1, ECX = arg2 (32-bit imm) */
    code_buffer_emit8(cb, 0xBE);  /* mov esi, imm32 */
    code_buffer_emit32(cb, (uint32_t)(opcode & 0xFFFFFFFFU));
    code_buffer_emit8(cb, 0xBA);  /* mov edx, imm32 */
    code_buffer_emit32(cb, (uint32_t)(arg1 & 0xFFFFFFFFU));
    code_buffer_emit8(cb, 0xB9);  /* mov ecx, imm32 */
    code_buffer_emit32(cb, (uint32_t)(arg2 & 0xFFFFFFFFU));
    /* RAX = helper_fn; call rax */
    emit_mov_imm64(cb, X86_RAX, (uintptr_t)helper_fn);
    code_buffer_emit8(cb, 0xFF);
    emit_modrm(cb, 3, 2, X86_RAX);  /* FF /2 = call *rax */
    /* pop 恢复 */
    code_buffer_emit8(cb, 0x5E);   /* pop rsi */
    code_buffer_emit8(cb, 0x5A);   /* pop rdx */
    code_buffer_emit8(cb, 0x59);   /* pop rcx */
    code_buffer_emit8(cb, 0x58);   /* pop rax */
}

static rosetta_status_t x86_64_compile(void *ctx, const ir_block_t *blk,
                                       code_buffer_t *cb, void *helper_fn)
{
    (void)ctx;

    for (uint32_t i = 0; i < blk->num_ops; i++) {
        const ir_op_t *op = &blk->ops[i];

        switch (op->opcode) {
        case IR_NOP:
            code_buffer_emit8(cb, 0x90);
            break;

        case IR_READ_CPU: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            uint32_t offset = op->src1.cpu_offset;
            emit_load_cpu_field(cb, dst, offset);
            break;
        }

        case IR_WRITE_CPU: {
            uint32_t offset = op->dst.cpu_offset;
            if (op->src1.type == IR_OPERAND_IMM) {
                int tmp = alloc_temp_reg(0);
                emit_mov_imm64(cb, tmp, (uint64_t)op->src1.imm);
                emit_store_cpu_field(cb, offset, tmp);
            } else {
                int src = alloc_temp_reg(op->src1.temp_id);
                emit_store_cpu_field(cb, offset, src);
            }
            break;
        }

        case IR_MOVI: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            emit_mov_imm64(cb, dst, (uint64_t)op->src1.imm);
            break;
        }

        case IR_MOV: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int src = alloc_temp_reg(op->src1.temp_id);
            if (dst != src) {
                emit_rex(cb, true, src, dst);
                code_buffer_emit8(cb, 0x89);
                emit_modrm(cb, 3, src, dst);
            }
            break;
        }

        case IR_ADD: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int src1 = alloc_temp_reg(op->src1.temp_id);
            int src2 = alloc_temp_reg(op->src2.temp_id);
            if (dst != src1) {
                emit_rex(cb, true, src1, dst);
                code_buffer_emit8(cb, 0x89);
                emit_modrm(cb, 3, src1, dst);
            }
            emit_add_rr(cb, dst, src2);
            break;
        }

        case IR_ADDI: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int src1 = alloc_temp_reg(op->src1.temp_id);
            if (dst != src1) {
                emit_rex(cb, true, src1, dst);
                code_buffer_emit8(cb, 0x89);
                emit_modrm(cb, 3, src1, dst);
            }
            int32_t imm = (int32_t)op->src2.imm;
            if (imm >= -128 && imm <= 127) {
                emit_rex(cb, true, 0, dst);
                code_buffer_emit8(cb, 0x83);
                emit_modrm(cb, 3, 0, dst);  /* /0 = ADD */
                code_buffer_emit8(cb, (uint8_t)(imm & 0xFF));
            } else {
                emit_rex(cb, true, 0, dst);
                code_buffer_emit8(cb, 0x81);
                emit_modrm(cb, 3, 0, dst);
                code_buffer_emit32(cb, (uint32_t)imm);
            }
            break;
        }

        case IR_SUB: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int src1 = alloc_temp_reg(op->src1.temp_id);
            int src2 = alloc_temp_reg(op->src2.temp_id);
            if (dst != src1) {
                emit_rex(cb, true, src1, dst);
                code_buffer_emit8(cb, 0x89);
                emit_modrm(cb, 3, src1, dst);
            }
            emit_sub_rr(cb, dst, src2);
            break;
        }

        case IR_SUBI: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int src1 = alloc_temp_reg(op->src1.temp_id);
            if (dst != src1) {
                emit_rex(cb, true, src1, dst);
                code_buffer_emit8(cb, 0x89);
                emit_modrm(cb, 3, src1, dst);
            }
            int32_t imm = (int32_t)op->src2.imm;
            if (imm >= -128 && imm <= 127) {
                emit_rex(cb, true, 5, dst);
                code_buffer_emit8(cb, 0x83);
                emit_modrm(cb, 3, 5, dst);
                code_buffer_emit8(cb, (uint8_t)(imm & 0xFF));
            } else {
                emit_rex(cb, true, 5, dst);
                code_buffer_emit8(cb, 0x81);
                emit_modrm(cb, 3, 5, dst);
                code_buffer_emit32(cb, (uint32_t)imm);
            }
            break;
        }

        case IR_AND: case IR_OR: case IR_XOR: {
            int dst = alloc_temp_reg(op->dst.temp_id);
            int src1 = alloc_temp_reg(op->src1.temp_id);
            int src2 = alloc_temp_reg(op->src2.temp_id);
            if (dst != src1) {
                emit_rex(cb, true, src1, dst);
                code_buffer_emit8(cb, 0x89);
                emit_modrm(cb, 3, src1, dst);
            }
            uint8_t opc;
            switch (op->opcode) {
            case IR_AND: opc = 0x21; break;
            case IR_OR:  opc = 0x09; break;
            case IR_XOR: opc = 0x31; break;
            default:     opc = 0x21; break;
            }
            emit_rex(cb, true, src2, dst);
            code_buffer_emit8(cb, opc);
            emit_modrm(cb, 3, src2, dst);
            break;
        }

        case IR_EXIT:
            /* 直接进入尾声（由 backend_compile 添加的 epilogue 处理） */
            break;

        case IR_FENCE_RW:
            /* MFENCE */
            code_buffer_emit8(cb, 0x0F);
            code_buffer_emit8(cb, 0xAE);
            code_buffer_emit8(cb, 0xF0);
            break;

        case IR_LABEL:
            break;

        case IR_HELPER_CALL: {
            if (helper_fn && op->dst.type == IR_OPERAND_IMM && op->src1.type == IR_OPERAND_IMM) {
                emit_helper_call(cb, helper_fn, (uint64_t)op->dst.imm,
                                (uint64_t)op->src1.imm,
                                op->src2.type == IR_OPERAND_IMM ? (uint64_t)op->src2.imm : 0);
            } else {
                code_buffer_emit8(cb, 0x90);
            }
            break;
        }

        case IR_SET_FLAGS:
        case IR_TRUNC32:
        case IR_ZEXT32:
        case IR_SHLI: case IR_SHRI: case IR_SARI:
        case IR_ANDI: case IR_ORI: case IR_XORI:
        case IR_LOAD8: case IR_LOAD16: case IR_LOAD32: case IR_LOAD64:
        case IR_LOADS8: case IR_LOADS16: case IR_LOADS32:
        case IR_STORE8: case IR_STORE16: case IR_STORE32: case IR_STORE64:
        case IR_CSEL_OP:
        case IR_MUL: case IR_SDIV: case IR_UDIV:
        case IR_NOT:
            /* TODO: 这些操作码需要完整实现 */
            code_buffer_emit8(cb, 0x90);  /* NOP 占位 */
            break;

        default:
            LOG_WARN("x86_64: unhandled IR op %s", ir_opcode_name(op->opcode));
            code_buffer_emit8(cb, 0x90);
            break;
        }
    }

    return ROSETTA_OK;
}

const backend_ops_t backend_x86_64_ops = {
    .name           = "x86-64",
    .arch           = ARCH_X86_64,
    .init           = x86_64_init,
    .destroy        = x86_64_destroy,
    .compile        = x86_64_compile,
    .emit_prologue  = x86_64_emit_prologue,
    .emit_epilogue  = x86_64_emit_epilogue,
};
