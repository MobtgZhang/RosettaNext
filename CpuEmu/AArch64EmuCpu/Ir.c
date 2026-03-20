#include "Aarch64Emu/Ir.h"
#include "Aarch64Emu/Log.h"
#include <stdio.h>
#include <string.h>

static const char *ir_op_names[] = {
    [IR_NOP] = "NOP",
    [IR_MOV] = "MOV", [IR_MOVI] = "MOVI",
    [IR_ADD] = "ADD", [IR_ADDI] = "ADDI",
    [IR_SUB] = "SUB", [IR_SUBI] = "SUBI",
    [IR_MUL] = "MUL", [IR_SMULH] = "SMULH", [IR_UMULH] = "UMULH",
    [IR_SDIV] = "SDIV", [IR_UDIV] = "UDIV",
    [IR_AND] = "AND", [IR_ANDI] = "ANDI",
    [IR_OR] = "OR", [IR_ORI] = "ORI",
    [IR_XOR] = "XOR", [IR_XORI] = "XORI",
    [IR_NOT] = "NOT",
    [IR_SHL] = "SHL", [IR_SHLI] = "SHLI",
    [IR_SHR] = "SHR", [IR_SHRI] = "SHRI",
    [IR_SAR] = "SAR", [IR_SARI] = "SARI",
    [IR_ROR_OP] = "ROR",
    [IR_CLZ_OP] = "CLZ", [IR_CLS_OP] = "CLS",
    [IR_RBIT_OP] = "RBIT", [IR_REV_OP] = "REV",
    [IR_BFEXT] = "BFEXT", [IR_BFINS] = "BFINS",
    [IR_SEXT8] = "SEXT8", [IR_SEXT16] = "SEXT16", [IR_SEXT32] = "SEXT32",
    [IR_ZEXT8] = "ZEXT8", [IR_ZEXT16] = "ZEXT16", [IR_ZEXT32] = "ZEXT32",
    [IR_TRUNC32] = "TRUNC32",
    [IR_CMP] = "CMP", [IR_CMPI] = "CMPI", [IR_TEST] = "TEST",
    [IR_CSEL_OP] = "CSEL",
    [IR_SET_FLAGS] = "SET_FLAGS",
    [IR_GET_FLAG_N] = "GET_N", [IR_GET_FLAG_Z] = "GET_Z",
    [IR_GET_FLAG_C] = "GET_C", [IR_GET_FLAG_V] = "GET_V",
    [IR_LOAD8] = "LD8", [IR_LOAD16] = "LD16",
    [IR_LOAD32] = "LD32", [IR_LOAD64] = "LD64",
    [IR_LOADS8] = "LDS8", [IR_LOADS16] = "LDS16", [IR_LOADS32] = "LDS32",
    [IR_STORE8] = "ST8", [IR_STORE16] = "ST16",
    [IR_STORE32] = "ST32", [IR_STORE64] = "ST64",
    [IR_FENCE_R] = "FENCE_R", [IR_FENCE_W] = "FENCE_W",
    [IR_FENCE_RW] = "FENCE_RW",
    [IR_BR] = "BR", [IR_BR_COND] = "BR_COND",
    [IR_CALL] = "CALL", [IR_RET_OP] = "RET", [IR_EXIT] = "EXIT",
    [IR_EXIT_COND] = "EXIT_COND",
    [IR_READ_CPU] = "RD_CPU", [IR_WRITE_CPU] = "WR_CPU",
    [IR_HELPER_CALL] = "HELPER", [IR_LABEL] = "LABEL",
};

const char *ir_opcode_name(ir_opcode_t op)
{
    if (op < IR_OP_COUNT && ir_op_names[op])
        return ir_op_names[op];
    return "???";
}

void ir_block_init(ir_block_t *blk, guest_addr_t pc)
{
    memset(blk, 0, sizeof(*blk));
    blk->guest_pc_start = pc;
}

void ir_block_reset(ir_block_t *blk)
{
    guest_addr_t pc = blk->guest_pc_start;
    memset(blk, 0, sizeof(*blk));
    blk->guest_pc_start = pc;
}

ir_operand_t ir_temp_new(ir_block_t *blk)
{
    ir_operand_t op = {
        .type = IR_OPERAND_TEMP,
        .temp_id = blk->next_temp++,
    };
    return op;
}

ir_operand_t ir_imm(int64_t val)
{
    ir_operand_t op = {
        .type = IR_OPERAND_IMM,
        .imm = val,
    };
    return op;
}

ir_operand_t ir_label_new(ir_block_t *blk)
{
    ir_operand_t op = {
        .type = IR_OPERAND_LABEL,
        .label_id = blk->next_label++,
    };
    return op;
}

ir_operand_t ir_cpu_field(uint32_t offset)
{
    ir_operand_t op = {
        .type = IR_OPERAND_CPU_FIELD,
        .cpu_offset = offset,
    };
    return op;
}

rosetta_status_t ir_emit(ir_block_t *blk, ir_opcode_t opcode,
                         ir_operand_t dst, ir_operand_t src1,
                         ir_operand_t src2, uint8_t width)
{
    if (blk->num_ops >= IR_MAX_OPS_PER_BLOCK) {
        LOG_ERROR("IR block overflow at guest PC 0x%lx", blk->guest_pc_start);
        return ROSETTA_ERR_TRANSLATE;
    }

    ir_op_t *op = &blk->ops[blk->num_ops++];
    op->opcode = opcode;
    op->dst = dst;
    op->src1 = src1;
    op->src2 = src2;
    op->width = width;
    op->guest_insn = (uint16_t)blk->guest_insn_count;
    return ROSETTA_OK;
}

rosetta_status_t ir_emit_label(ir_block_t *blk, ir_operand_t label)
{
    ir_operand_t none = { .type = IR_OPERAND_NONE };
    return ir_emit(blk, IR_LABEL, label, none, none, 0);
}

static void print_operand(const ir_operand_t *op)
{
    switch (op->type) {
    case IR_OPERAND_NONE:      printf("_");         break;
    case IR_OPERAND_TEMP:      printf("t%u", op->temp_id); break;
    case IR_OPERAND_IMM:       printf("#0x%lx", (uint64_t)op->imm); break;
    case IR_OPERAND_LABEL:     printf("L%u", op->label_id); break;
    case IR_OPERAND_CPU_FIELD: printf("cpu[%u]", op->cpu_offset); break;
    case IR_OPERAND_HELPER:    printf("fn(%p)", op->helper_fn); break;
    }
}

void ir_block_dump(const ir_block_t *blk)
{
    printf("=== IR Block: guest 0x%lx..0x%lx (%u insns, %u ops) ===\n",
           blk->guest_pc_start, blk->guest_pc_end,
           blk->guest_insn_count, blk->num_ops);

    for (uint32_t i = 0; i < blk->num_ops; i++) {
        const ir_op_t *op = &blk->ops[i];
        if (op->opcode == IR_LABEL) {
            printf("  L%u:\n", op->dst.label_id);
            continue;
        }
        printf("  %4u: %-10s ", i, ir_opcode_name(op->opcode));
        print_operand(&op->dst);
        if (op->src1.type != IR_OPERAND_NONE) {
            printf(", ");
            print_operand(&op->src1);
        }
        if (op->src2.type != IR_OPERAND_NONE) {
            printf(", ");
            print_operand(&op->src2);
        }
        if (op->width)
            printf("  [%dbit]", op->width);
        printf("\n");
    }
}
