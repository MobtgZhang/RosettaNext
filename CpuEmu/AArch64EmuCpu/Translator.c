#include "Aarch64Emu/Translator.h"
#include "Aarch64Emu/Log.h"
#include <stddef.h>
#include <string.h>

void translator_init(translator_t *trans, cpu_state_t *cpu, ir_block_t *blk)
{
    memset(trans, 0, sizeof(*trans));
    trans->cpu = cpu;
    trans->ir_blk = blk;
}

/* 生成读取 guest 寄存器的 IR */
static ir_operand_t emit_read_gpr(ir_block_t *blk, uint8_t reg, bool is64)
{
    ir_operand_t tmp = ir_temp_new(blk);
    ir_operand_t none = { .type = IR_OPERAND_NONE };
    uint8_t width = is64 ? 64 : 32;

    if (reg == 31) {
        ir_emit(blk, IR_MOVI, tmp, ir_imm(0), none, width);
    } else {
        uint32_t offset = (uint32_t)offsetof(cpu_state_t, x[0]) + reg * 8;
        ir_emit(blk, IR_READ_CPU, tmp, ir_cpu_field(offset), none, width);
        if (!is64) {
            ir_operand_t trunc = ir_temp_new(blk);
            ir_emit(blk, IR_TRUNC32, trunc, tmp, none, 32);
            return trunc;
        }
    }
    return tmp;
}

/* 生成写入 guest 寄存器的 IR */
static void emit_write_gpr(ir_block_t *blk, uint8_t reg, ir_operand_t val,
                            bool is64)
{
    if (reg == 31) return;
    ir_operand_t none = { .type = IR_OPERAND_NONE };
    uint32_t offset = (uint32_t)offsetof(cpu_state_t, x[0]) + reg * 8;

    if (!is64) {
        ir_operand_t ext = ir_temp_new(blk);
        ir_emit(blk, IR_ZEXT32, ext, val, none, 64);
        ir_emit(blk, IR_WRITE_CPU, ir_cpu_field(offset), ext, none, 64);
    } else {
        ir_emit(blk, IR_WRITE_CPU, ir_cpu_field(offset), val, none, 64);
    }
}

/* 生成读取 SP 的 IR */
static ir_operand_t emit_read_sp(ir_block_t *blk)
{
    ir_operand_t tmp = ir_temp_new(blk);
    ir_operand_t none = { .type = IR_OPERAND_NONE };
    uint32_t offset = (uint32_t)offsetof(cpu_state_t, sp);
    ir_emit(blk, IR_READ_CPU, tmp, ir_cpu_field(offset), none, 64);
    return tmp;
}

/* 翻译单条指令 */
static rosetta_status_t translate_insn(translator_t *trans,
                                       const aarch64_insn_t *insn,
                                       guest_addr_t pc)
{
    ir_block_t *blk = trans->ir_blk;
    ir_operand_t none = { .type = IR_OPERAND_NONE };
    uint8_t width = insn->is64bit ? 64 : 32;

    switch (insn->opcode) {
    case OP_ADD: case OP_ADDS: {
        ir_operand_t rn = emit_read_gpr(blk, insn->rn, insn->is64bit);
        ir_operand_t rm;

        if (insn->iclass == INSN_CLASS_DP_IMM) {
            rm = ir_imm(insn->imm);
            ir_operand_t dst = ir_temp_new(blk);
            ir_emit(blk, IR_ADDI, dst, rn, rm, width);
            emit_write_gpr(blk, insn->rd, dst, insn->is64bit);
            if (insn->sets_flags)
                ir_emit(blk, IR_SET_FLAGS, none, dst, none, width);
        } else {
            rm = emit_read_gpr(blk, insn->rm, insn->is64bit);
            if (insn->shift_amount > 0) {
                ir_operand_t shifted = ir_temp_new(blk);
                ir_opcode_t shift_op;
                switch (insn->shift) {
                case SHIFT_LSL: shift_op = IR_SHLI; break;
                case SHIFT_LSR: shift_op = IR_SHRI; break;
                case SHIFT_ASR: shift_op = IR_SARI; break;
                default:        shift_op = IR_SHLI; break;
                }
                ir_emit(blk, shift_op, shifted, rm,
                        ir_imm(insn->shift_amount), width);
                rm = shifted;
            }
            ir_operand_t dst = ir_temp_new(blk);
            ir_emit(blk, IR_ADD, dst, rn, rm, width);
            emit_write_gpr(blk, insn->rd, dst, insn->is64bit);
            if (insn->sets_flags)
                ir_emit(blk, IR_SET_FLAGS, none, dst, none, width);
        }
        return ROSETTA_OK;
    }

    case OP_SUB: case OP_SUBS: {
        ir_operand_t rn = emit_read_gpr(blk, insn->rn, insn->is64bit);
        ir_operand_t dst = ir_temp_new(blk);

        if (insn->iclass == INSN_CLASS_DP_IMM) {
            ir_emit(blk, IR_SUBI, dst, rn, ir_imm(insn->imm), width);
        } else {
            ir_operand_t rm = emit_read_gpr(blk, insn->rm, insn->is64bit);
            ir_emit(blk, IR_SUB, dst, rn, rm, width);
        }
        emit_write_gpr(blk, insn->rd, dst, insn->is64bit);
        if (insn->sets_flags)
            ir_emit(blk, IR_SET_FLAGS, none, dst, none, width);
        return ROSETTA_OK;
    }

    case OP_AND: case OP_ANDS:
    case OP_ORR: case OP_EOR: {
        ir_operand_t rn = emit_read_gpr(blk, insn->rn, insn->is64bit);
        ir_operand_t rm;
        ir_opcode_t ir_op;

        switch (insn->opcode) {
        case OP_AND: case OP_ANDS: ir_op = IR_AND; break;
        case OP_ORR:               ir_op = IR_OR;  break;
        case OP_EOR:               ir_op = IR_XOR; break;
        default:                   ir_op = IR_AND; break;
        }

        if (insn->iclass == INSN_CLASS_DP_IMM) {
            rm = ir_imm(insn->imm);
            ir_op = (ir_op == IR_AND) ? IR_ANDI :
                    (ir_op == IR_OR)  ? IR_ORI  : IR_XORI;
        } else {
            rm = emit_read_gpr(blk, insn->rm, insn->is64bit);
        }
        ir_operand_t dst = ir_temp_new(blk);
        ir_emit(blk, ir_op, dst, rn, rm, width);
        emit_write_gpr(blk, insn->rd, dst, insn->is64bit);
        if (insn->sets_flags)
            ir_emit(blk, IR_SET_FLAGS, none, dst, none, width);
        return ROSETTA_OK;
    }

    case OP_MOVZ: {
        int64_t val = insn->imm << insn->imm2;
        ir_operand_t dst = ir_temp_new(blk);
        ir_emit(blk, IR_MOVI, dst, ir_imm(val), none, width);
        emit_write_gpr(blk, insn->rd, dst, insn->is64bit);
        return ROSETTA_OK;
    }

    case OP_MOVN: {
        int64_t val = ~(insn->imm << insn->imm2);
        if (!insn->is64bit)
            val &= 0xFFFFFFFF;
        ir_operand_t dst = ir_temp_new(blk);
        ir_emit(blk, IR_MOVI, dst, ir_imm(val), none, width);
        emit_write_gpr(blk, insn->rd, dst, insn->is64bit);
        return ROSETTA_OK;
    }

    case OP_MOVK: {
        ir_operand_t old = emit_read_gpr(blk, insn->rd, insn->is64bit);
        uint64_t mask = ~(0xFFFFULL << insn->imm2);
        ir_operand_t masked = ir_temp_new(blk);
        ir_emit(blk, IR_ANDI, masked, old, ir_imm((int64_t)mask), width);

        int64_t new_bits = insn->imm << insn->imm2;
        ir_operand_t dst = ir_temp_new(blk);
        ir_emit(blk, IR_ORI, dst, masked, ir_imm(new_bits), width);
        emit_write_gpr(blk, insn->rd, dst, insn->is64bit);
        return ROSETTA_OK;
    }

    case OP_ADR: case OP_ADRP: {
        int64_t addr;
        if (insn->opcode == OP_ADRP) {
            addr = (int64_t)(pc & ~0xFFFULL) + insn->imm;
        } else {
            addr = (int64_t)pc + insn->imm;
        }
        ir_operand_t dst = ir_temp_new(blk);
        ir_emit(blk, IR_MOVI, dst, ir_imm(addr), none, 64);
        emit_write_gpr(blk, insn->rd, dst, true);
        return ROSETTA_OK;
    }

    case OP_MADD: case OP_MSUB: {
        ir_operand_t rn = emit_read_gpr(blk, insn->rn, insn->is64bit);
        ir_operand_t rm = emit_read_gpr(blk, insn->rm, insn->is64bit);
        ir_operand_t ra = emit_read_gpr(blk, insn->ra, insn->is64bit);
        ir_operand_t product = ir_temp_new(blk);
        ir_emit(blk, IR_MUL, product, rn, rm, width);
        ir_operand_t dst = ir_temp_new(blk);
        if (insn->opcode == OP_MADD)
            ir_emit(blk, IR_ADD, dst, ra, product, width);
        else
            ir_emit(blk, IR_SUB, dst, ra, product, width);
        emit_write_gpr(blk, insn->rd, dst, insn->is64bit);
        return ROSETTA_OK;
    }

    case OP_SDIV: case OP_UDIV: {
        ir_operand_t rn = emit_read_gpr(blk, insn->rn, insn->is64bit);
        ir_operand_t rm = emit_read_gpr(blk, insn->rm, insn->is64bit);
        ir_operand_t dst = ir_temp_new(blk);
        ir_opcode_t op = (insn->opcode == OP_SDIV) ? IR_SDIV : IR_UDIV;
        ir_emit(blk, op, dst, rn, rm, width);
        emit_write_gpr(blk, insn->rd, dst, insn->is64bit);
        return ROSETTA_OK;
    }

    /* 加载指令 */
    case OP_LDR: case OP_LDRB: case OP_LDRH:
    case OP_LDRSB: case OP_LDRSH: case OP_LDRSW: {
        ir_operand_t base = (insn->rn == 31) ?
            emit_read_sp(blk) :
            emit_read_gpr(blk, insn->rn, true);

        ir_operand_t addr = base;
        if (insn->addr_mode == ADDR_PRE_INDEX || insn->addr_mode == ADDR_OFFSET) {
            addr = ir_temp_new(blk);
            ir_emit(blk, IR_ADDI, addr, base, ir_imm(insn->imm), 64);
        }

        ir_operand_t val = ir_temp_new(blk);
        ir_opcode_t ld_op;
        switch (insn->access_size) {
        case 1: ld_op = insn->is_signed ? IR_LOADS8  : IR_LOAD8;  break;
        case 2: ld_op = insn->is_signed ? IR_LOADS16 : IR_LOAD16; break;
        case 4: ld_op = insn->is_signed ? IR_LOADS32 : IR_LOAD32; break;
        default: ld_op = IR_LOAD64; break;
        }
        ir_emit(blk, ld_op, val, addr, none, 64);
        emit_write_gpr(blk, insn->rd, val, insn->is64bit || insn->is_signed);

        if (insn->addr_mode == ADDR_PRE_INDEX) {
            if (insn->rn == 31) {
                uint32_t sp_off = (uint32_t)offsetof(cpu_state_t, sp);
                ir_emit(blk, IR_WRITE_CPU, ir_cpu_field(sp_off), addr, none, 64);
            } else {
                emit_write_gpr(blk, insn->rn, addr, true);
            }
        } else if (insn->addr_mode == ADDR_POST_INDEX) {
            ir_operand_t new_base = ir_temp_new(blk);
            ir_emit(blk, IR_ADDI, new_base, base, ir_imm(insn->imm), 64);
            if (insn->rn == 31) {
                uint32_t sp_off = (uint32_t)offsetof(cpu_state_t, sp);
                ir_emit(blk, IR_WRITE_CPU, ir_cpu_field(sp_off), new_base, none, 64);
            } else {
                emit_write_gpr(blk, insn->rn, new_base, true);
            }
        }
        return ROSETTA_OK;
    }

    /* 存储指令 */
    case OP_STR: case OP_STRB: case OP_STRH: {
        ir_operand_t base = (insn->rn == 31) ?
            emit_read_sp(blk) :
            emit_read_gpr(blk, insn->rn, true);
        ir_operand_t val = emit_read_gpr(blk, insn->rd, insn->is64bit);

        ir_operand_t addr = base;
        if (insn->addr_mode == ADDR_PRE_INDEX || insn->addr_mode == ADDR_OFFSET) {
            addr = ir_temp_new(blk);
            ir_emit(blk, IR_ADDI, addr, base, ir_imm(insn->imm), 64);
        }

        ir_opcode_t st_op;
        switch (insn->access_size) {
        case 1: st_op = IR_STORE8;  break;
        case 2: st_op = IR_STORE16; break;
        case 4: st_op = IR_STORE32; break;
        default: st_op = IR_STORE64; break;
        }
        ir_emit(blk, st_op, addr, val, none, 64);

        if (insn->addr_mode == ADDR_PRE_INDEX || insn->addr_mode == ADDR_POST_INDEX) {
            ir_operand_t wb_addr;
            if (insn->addr_mode == ADDR_POST_INDEX) {
                wb_addr = ir_temp_new(blk);
                ir_emit(blk, IR_ADDI, wb_addr, base, ir_imm(insn->imm), 64);
            } else {
                wb_addr = addr;
            }
            if (insn->rn == 31) {
                uint32_t sp_off = (uint32_t)offsetof(cpu_state_t, sp);
                ir_emit(blk, IR_WRITE_CPU, ir_cpu_field(sp_off), wb_addr, none, 64);
            } else {
                emit_write_gpr(blk, insn->rn, wb_addr, true);
            }
        }
        return ROSETTA_OK;
    }

    /* 分支指令 */
    case OP_B: {
        int64_t target = (int64_t)pc + insn->imm;
        uint32_t pc_off = (uint32_t)offsetof(cpu_state_t, pc);
        ir_emit(blk, IR_WRITE_CPU, ir_cpu_field(pc_off), ir_imm(target), none, 64);
        ir_emit(blk, IR_EXIT, none, none, none, 0);
        trans->block_end = true;
        return ROSETTA_OK;
    }

    case OP_BL: {
        /* 保存返回地址到 x30 */
        ir_operand_t ret_addr = ir_temp_new(blk);
        ir_emit(blk, IR_MOVI, ret_addr, ir_imm((int64_t)(pc + 4)), none, 64);
        emit_write_gpr(blk, 30, ret_addr, true);

        int64_t target = (int64_t)pc + insn->imm;
        uint32_t pc_off = (uint32_t)offsetof(cpu_state_t, pc);
        ir_emit(blk, IR_WRITE_CPU, ir_cpu_field(pc_off), ir_imm(target), none, 64);
        ir_emit(blk, IR_EXIT, none, none, none, 0);
        trans->block_end = true;
        return ROSETTA_OK;
    }

    case OP_BR: case OP_BLR: {
        if (insn->opcode == OP_BLR) {
            ir_operand_t ret_addr = ir_temp_new(blk);
            ir_emit(blk, IR_MOVI, ret_addr, ir_imm((int64_t)(pc + 4)), none, 64);
            emit_write_gpr(blk, 30, ret_addr, true);
        }
        ir_operand_t target = emit_read_gpr(blk, insn->rn, true);
        uint32_t pc_off = (uint32_t)offsetof(cpu_state_t, pc);
        ir_emit(blk, IR_WRITE_CPU, ir_cpu_field(pc_off), target, none, 64);
        ir_emit(blk, IR_EXIT, none, none, none, 0);
        trans->block_end = true;
        return ROSETTA_OK;
    }

    case OP_RET: {
        ir_operand_t target = emit_read_gpr(blk, insn->rn, true);
        uint32_t pc_off = (uint32_t)offsetof(cpu_state_t, pc);
        ir_emit(blk, IR_WRITE_CPU, ir_cpu_field(pc_off), target, none, 64);
        ir_emit(blk, IR_EXIT, none, none, none, 0);
        trans->block_end = true;
        return ROSETTA_OK;
    }

    case OP_CSEL: case OP_CSINC: case OP_CSINV: case OP_CSNEG: {
        ir_operand_t rn = emit_read_gpr(blk, insn->rn, insn->is64bit);
        ir_operand_t rm = emit_read_gpr(blk, insn->rm, insn->is64bit);
        ir_operand_t dst = ir_temp_new(blk);
        ir_emit(blk, IR_CSEL_OP, dst, rn, rm, width);
        emit_write_gpr(blk, insn->rd, dst, insn->is64bit);
        return ROSETTA_OK;
    }

    /* 系统指令 */
    case OP_NOP: case OP_HINT:
        return ROSETTA_OK;

    case OP_SVC: {
        uint32_t pc_off = (uint32_t)offsetof(cpu_state_t, pc);
        ir_emit(blk, IR_WRITE_CPU, ir_cpu_field(pc_off),
                ir_imm((int64_t)pc), none, 64);
        ir_emit(blk, IR_EXIT, none, ir_imm(2), none, 0);
        trans->block_end = true;
        return ROSETTA_OK;
    }

    case OP_HVC:
    case OP_SMC: {
        /* UEFI/固件调用：陷入宿主机，opcode + imm16 传给 helper，结果通过 cpu 写回 */
        ir_emit(blk, IR_HELPER_CALL, ir_imm(insn->opcode), ir_imm(insn->imm), none, 0);
        trans->block_end = false;
        return ROSETTA_OK;
    }

    case OP_MSR: case OP_MRS: {
        /* 调用辅助函数处理系统寄存器 */
        uint32_t pc_off = (uint32_t)offsetof(cpu_state_t, pc);
        ir_emit(blk, IR_WRITE_CPU, ir_cpu_field(pc_off),
                ir_imm((int64_t)pc), none, 64);
        ir_emit(blk, IR_HELPER_CALL, ir_imm(insn->opcode),
                ir_imm(insn->sysreg_id), none, 0);
        return ROSETTA_OK;
    }

    case OP_DMB: case OP_DSB:
        ir_emit(blk, IR_FENCE_RW, none, none, none, 0);
        return ROSETTA_OK;

    case OP_ISB:
        ir_emit(blk, IR_EXIT, none, none, none, 0);
        trans->block_end = true;
        return ROSETTA_OK;

    case OP_WFI:
        ir_emit(blk, IR_EXIT, none, ir_imm(1), none, 0);
        trans->block_end = true;
        return ROSETTA_OK;

    /* PAC 指令 - 调用辅助函数 */
    case OP_PACIASP: case OP_PACIBSP:
    case OP_AUTIASP: case OP_AUTIBSP: {
        ir_emit(blk, IR_HELPER_CALL, ir_imm(insn->opcode), none, none, 0);
        return ROSETTA_OK;
    }

    case OP_BTI:
        return ROSETTA_OK;

    default:
        LOG_WARN("Unimplemented opcode: %s (0x%08x) at PC=0x%lx",
                 aarch64_opcode_name(insn->opcode), insn->raw, pc);
        return ROSETTA_ERR_UNIMPL;
    }
}

rosetta_status_t translator_translate_block(translator_t *trans,
                                            guest_addr_t guest_pc,
                                            guest_read32_fn read_fn,
                                            void *opaque)
{
    ir_block_t *blk = trans->ir_blk;
    ir_block_init(blk, guest_pc);
    trans->pc = guest_pc;
    trans->block_end = false;
    trans->insn_count = 0;

    while (!trans->block_end && trans->insn_count < MAX_BLOCK_INSNS) {
        uint32_t raw = read_fn(trans->pc, opaque);

        aarch64_insn_t insn;
        rosetta_status_t st = aarch64_decode(raw, &insn);
        if (st != ROSETTA_OK) {
            LOG_ERROR("Decode failed at 0x%lx: 0x%08x", trans->pc, raw);
            return st;
        }

        st = translate_insn(trans, &insn, trans->pc);
        if (st == ROSETTA_ERR_UNIMPL) {
            /* 遇到未实现指令，结束当前块，退出到解释器 */
            ir_operand_t none = { .type = IR_OPERAND_NONE };
            uint32_t pc_off = (uint32_t)offsetof(cpu_state_t, pc);
            ir_emit(blk, IR_WRITE_CPU, ir_cpu_field(pc_off),
                    ir_imm((int64_t)trans->pc), none, 64);
            ir_emit(blk, IR_EXIT, none, ir_imm(3), none, 0);
            trans->block_end = true;
        } else if (st != ROSETTA_OK) {
            return st;
        }

        trans->pc += 4;
        trans->insn_count++;
        blk->guest_insn_count++;
    }

    blk->guest_pc_end = trans->pc;
    return ROSETTA_OK;
}
