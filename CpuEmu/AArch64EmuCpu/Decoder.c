#include "Aarch64Emu/Decoder.h"
#include "Aarch64Emu/Log.h"
#include <string.h>

static const char *opcode_names[] = {
    [OP_INVALID] = "INVALID",
    [OP_ADD] = "ADD", [OP_ADDS] = "ADDS", [OP_SUB] = "SUB", [OP_SUBS] = "SUBS",
    [OP_ADC] = "ADC", [OP_ADCS] = "ADCS", [OP_SBC] = "SBC", [OP_SBCS] = "SBCS",
    [OP_NEG] = "NEG", [OP_NEGS] = "NEGS",
    [OP_AND] = "AND", [OP_ANDS] = "ANDS", [OP_ORR] = "ORR", [OP_ORN] = "ORN",
    [OP_EOR] = "EOR", [OP_EON] = "EON", [OP_BIC] = "BIC", [OP_BICS] = "BICS",
    [OP_TST] = "TST",
    [OP_LSL] = "LSL", [OP_LSR] = "LSR", [OP_ASR] = "ASR", [OP_ROR] = "ROR",
    [OP_MOV] = "MOV", [OP_MOVZ] = "MOVZ", [OP_MOVN] = "MOVN", [OP_MOVK] = "MOVK",
    [OP_BFM] = "BFM", [OP_SBFM] = "SBFM", [OP_UBFM] = "UBFM",
    [OP_EXTR] = "EXTR",
    [OP_MUL] = "MUL", [OP_MADD] = "MADD", [OP_MSUB] = "MSUB",
    [OP_SMULL] = "SMULL", [OP_UMULL] = "UMULL",
    [OP_SMULH] = "SMULH", [OP_UMULH] = "UMULH",
    [OP_SDIV] = "SDIV", [OP_UDIV] = "UDIV",
    [OP_CMP] = "CMP", [OP_CMN] = "CMN", [OP_CCMP] = "CCMP", [OP_CCMN] = "CCMN",
    [OP_CSEL] = "CSEL", [OP_CSINC] = "CSINC", [OP_CSINV] = "CSINV", [OP_CSNEG] = "CSNEG",
    [OP_CSET] = "CSET", [OP_CSETM] = "CSETM",
    [OP_CLZ] = "CLZ", [OP_CLS] = "CLS", [OP_RBIT] = "RBIT", [OP_REV] = "REV",
    [OP_REV16] = "REV16", [OP_REV32] = "REV32",
    [OP_ADR] = "ADR", [OP_ADRP] = "ADRP",
    [OP_B] = "B", [OP_BL] = "BL", [OP_BR] = "BR", [OP_BLR] = "BLR", [OP_RET] = "RET",
    [OP_B_COND] = "B.cond",
    [OP_CBZ] = "CBZ", [OP_CBNZ] = "CBNZ",
    [OP_TBZ] = "TBZ", [OP_TBNZ] = "TBNZ",
    [OP_LDR] = "LDR", [OP_LDRB] = "LDRB", [OP_LDRH] = "LDRH",
    [OP_LDRSB] = "LDRSB", [OP_LDRSH] = "LDRSH", [OP_LDRSW] = "LDRSW",
    [OP_LDP] = "LDP", [OP_LDPSW] = "LDPSW",
    [OP_LDAR] = "LDAR", [OP_LDAXR] = "LDAXR", [OP_LDXR] = "LDXR",
    [OP_LDR_LIT] = "LDR(lit)",
    [OP_STR] = "STR", [OP_STRB] = "STRB", [OP_STRH] = "STRH",
    [OP_STP] = "STP",
    [OP_STLR] = "STLR", [OP_STXR] = "STXR", [OP_STLXR] = "STLXR",
    [OP_SVC] = "SVC", [OP_HVC] = "HVC", [OP_SMC] = "SMC",
    [OP_MSR] = "MSR", [OP_MRS] = "MRS",
    [OP_NOP] = "NOP", [OP_WFI] = "WFI", [OP_WFE] = "WFE",
    [OP_SEV] = "SEV", [OP_SEVL] = "SEVL",
    [OP_ISB] = "ISB", [OP_DSB] = "DSB", [OP_DMB] = "DMB",
    [OP_CLREX] = "CLREX", [OP_YIELD] = "YIELD", [OP_HINT] = "HINT",
    [OP_PACIA] = "PACIA", [OP_PACIB] = "PACIB",
    [OP_PACDA] = "PACDA", [OP_PACDB] = "PACDB",
    [OP_AUTIA] = "AUTIA", [OP_AUTIB] = "AUTIB",
    [OP_AUTDA] = "AUTDA", [OP_AUTDB] = "AUTDB",
    [OP_PACIASP] = "PACIASP", [OP_PACIBSP] = "PACIBSP",
    [OP_AUTIASP] = "AUTIASP", [OP_AUTIBSP] = "AUTIBSP",
    [OP_XPACI] = "XPACI", [OP_XPACD] = "XPACD",
    [OP_RETAA] = "RETAA", [OP_RETAB] = "RETAB",
    [OP_BTI] = "BTI",
};

static const char *cond_names[] = {
    "EQ", "NE", "CS", "CC", "MI", "PL", "VS", "VC",
    "HI", "LS", "GE", "LT", "GT", "LE", "AL", "NV"
};

const char *aarch64_opcode_name(aarch64_opcode_t op)
{
    if (op < OP_COUNT && opcode_names[op])
        return opcode_names[op];
    return "???";
}

const char *aarch64_cond_name(aarch64_cond_t cond)
{
    return cond_names[cond & 0xF];
}

/* ===== 解码辅助宏 ===== */

#define FIELD(raw, hi, lo)  (((raw) >> (lo)) & ((1U << ((hi) - (lo) + 1)) - 1))
#define BIT_AT(raw, n)      (((raw) >> (n)) & 1)
#define SF(raw)             BIT_AT(raw, 31)  /* 64-bit 标志 */

/* 符号扩展 */
static int64_t sign_extend(uint64_t val, unsigned bits)
{
    return (int64_t)(val << (64 - bits)) >> (64 - bits);
}

/* ===== 数据处理 - 立即数 ===== */

static rosetta_status_t decode_dp_imm(uint32_t raw, aarch64_insn_t *insn)
{
    uint32_t op0 = FIELD(raw, 25, 23);
    insn->iclass = INSN_CLASS_DP_IMM;
    insn->is64bit = SF(raw);

    switch (op0) {
    case 0: case 1: {
        /* PC-rel addressing: ADR/ADRP */
        uint32_t immlo = FIELD(raw, 30, 29);
        uint32_t immhi = FIELD(raw, 23, 5);
        insn->rd = FIELD(raw, 4, 0);
        int64_t imm = sign_extend(((uint64_t)immhi << 2) | immlo, 21);
        if (BIT_AT(raw, 31)) {
            insn->opcode = OP_ADRP;
            insn->imm = imm << 12;
        } else {
            insn->opcode = OP_ADR;
            insn->imm = imm;
        }
        insn->is64bit = true;
        return ROSETTA_OK;
    }
    case 2: case 3: {
        /* Add/Sub immediate */
        bool is_sub = BIT_AT(raw, 30);
        bool set_flags = BIT_AT(raw, 29);
        uint32_t shift = BIT_AT(raw, 22) ? 12 : 0;
        uint32_t imm12 = FIELD(raw, 21, 10);

        insn->rd = FIELD(raw, 4, 0);
        insn->rn = FIELD(raw, 9, 5);
        insn->imm = (uint64_t)imm12 << shift;

        if (is_sub) {
            insn->opcode = set_flags ? OP_SUBS : OP_SUB;
        } else {
            insn->opcode = set_flags ? OP_ADDS : OP_ADD;
        }
        insn->sets_flags = set_flags;
        return ROSETTA_OK;
    }
    case 4: {
        /* Logical immediate */
        uint32_t opc = FIELD(raw, 30, 29);
        uint32_t N = BIT_AT(raw, 22);
        uint32_t immr = FIELD(raw, 21, 16);
        uint32_t imms = FIELD(raw, 15, 10);
        insn->rd = FIELD(raw, 4, 0);
        insn->rn = FIELD(raw, 9, 5);

        /*
         * AArch64 逻辑立即数使用 bitmask 编码。
         * N:immr:imms 决定一个位模式。简化实现：存储原始编码。
         */
        insn->imm = (int64_t)(((uint64_t)N << 12) | ((uint64_t)immr << 6) | imms);
        insn->imm2 = (uint32_t)((N << 12) | (immr << 6) | imms);

        switch (opc) {
        case 0: insn->opcode = OP_AND; break;
        case 1: insn->opcode = OP_ORR; break;
        case 2: insn->opcode = OP_EOR; break;
        case 3: insn->opcode = OP_ANDS; insn->sets_flags = true; break;
        }
        return ROSETTA_OK;
    }
    case 5: {
        /* Move wide */
        uint32_t opc = FIELD(raw, 30, 29);
        uint32_t hw = FIELD(raw, 22, 21);
        uint32_t imm16 = FIELD(raw, 20, 5);

        insn->rd = FIELD(raw, 4, 0);
        insn->imm = imm16;
        insn->imm2 = hw * 16;

        switch (opc) {
        case 0: insn->opcode = OP_MOVN; break;
        case 2: insn->opcode = OP_MOVZ; break;
        case 3: insn->opcode = OP_MOVK; break;
        default: return ROSETTA_ERR_DECODE;
        }
        return ROSETTA_OK;
    }
    case 6: {
        /* Bitfield */
        uint32_t opc = FIELD(raw, 30, 29);
        insn->rd = FIELD(raw, 4, 0);
        insn->rn = FIELD(raw, 9, 5);
        insn->imm = FIELD(raw, 21, 16);   /* immr */
        insn->imm2 = FIELD(raw, 15, 10);  /* imms */

        switch (opc) {
        case 0: insn->opcode = OP_SBFM; break;
        case 1: insn->opcode = OP_BFM;  break;
        case 2: insn->opcode = OP_UBFM; break;
        default: return ROSETTA_ERR_DECODE;
        }
        return ROSETTA_OK;
    }
    case 7: {
        /* Extract */
        insn->opcode = OP_EXTR;
        insn->rd = FIELD(raw, 4, 0);
        insn->rn = FIELD(raw, 9, 5);
        insn->rm = FIELD(raw, 20, 16);
        insn->imm = FIELD(raw, 15, 10);  /* imms = lsb */
        return ROSETTA_OK;
    }
    default:
        return ROSETTA_ERR_DECODE;
    }
}

/* ===== 分支指令 ===== */

static rosetta_status_t decode_branch(uint32_t raw, aarch64_insn_t *insn)
{
    insn->iclass = INSN_CLASS_BRANCH;
    insn->is64bit = true;

    uint32_t op0 = FIELD(raw, 31, 29);
    uint32_t op1 = FIELD(raw, 25, 22);

    /* Conditional branch: B.cond */
    if (FIELD(raw, 31, 25) == 0x2A) {  /* 0101010 */
        insn->opcode = OP_B_COND;
        insn->cond = (aarch64_cond_t)FIELD(raw, 3, 0);
        insn->imm = sign_extend(FIELD(raw, 23, 5), 19) << 2;
        return ROSETTA_OK;
    }

    /* CBZ/CBNZ */
    if (FIELD(raw, 30, 25) == 0x1A) {  /* x011010 */
        insn->is64bit = SF(raw);
        insn->opcode = BIT_AT(raw, 24) ? OP_CBNZ : OP_CBZ;
        insn->rn = FIELD(raw, 4, 0);
        insn->imm = sign_extend(FIELD(raw, 23, 5), 19) << 2;
        return ROSETTA_OK;
    }

    /* TBZ/TBNZ */
    if (FIELD(raw, 30, 25) == 0x1B) {  /* x011011 */
        insn->opcode = BIT_AT(raw, 24) ? OP_TBNZ : OP_TBZ;
        insn->rn = FIELD(raw, 4, 0);
        insn->imm = sign_extend(FIELD(raw, 18, 5), 14) << 2;
        insn->imm2 = (BIT_AT(raw, 31) << 5) | FIELD(raw, 23, 19);
        return ROSETTA_OK;
    }

    /* Unconditional branch immediate: B/BL */
    if ((raw & 0x7C000000) == 0x14000000) {
        insn->opcode = BIT_AT(raw, 31) ? OP_BL : OP_B;
        insn->imm = sign_extend(FIELD(raw, 25, 0), 26) << 2;
        return ROSETTA_OK;
    }

    /* Unconditional branch register: BR/BLR/RET */
    if (FIELD(raw, 31, 25) == 0x6B) {
        uint32_t opc = FIELD(raw, 24, 21);
        insn->rn = FIELD(raw, 9, 5);

        switch (opc) {
        case 0: insn->opcode = OP_BR;  break;
        case 1: insn->opcode = OP_BLR; break;
        case 2: insn->opcode = OP_RET; break;
        default:
            /* PAC variants */
            if (opc == 8 && FIELD(raw, 20, 10) == 0x7FF) {
                insn->opcode = BIT_AT(raw, 10) ? OP_RETAB : OP_RETAA;
                return ROSETTA_OK;
            }
            return ROSETTA_ERR_DECODE;
        }
        return ROSETTA_OK;
    }

    /* Exception generation (SVC/HVC/SMC) - 必须在 MSR/MRS 之前 */
    /* SVC/HVC/SMC #imm16, imm16 in bits [20:5] */
    if ((raw & 0xFFE0001F) == 0xD4000001) {
        insn->opcode = OP_SVC;
        insn->imm = (raw >> 5) & 0xFFFF;
        return ROSETTA_OK;
    }
    if ((raw & 0xFFE0001F) == 0xD4000002) {
        insn->opcode = OP_HVC;
        insn->imm = (raw >> 5) & 0xFFFF;
        return ROSETTA_OK;
    }
    if ((raw & 0xFFE0001F) == 0xD4000003) {
        insn->opcode = OP_SMC;
        insn->imm = (raw >> 5) & 0xFFFF;
        return ROSETTA_OK;
    }

    /* HINT 指令族 (NOP/WFI/WFE/SEV/BTI/PAC*SP 等) - 必须在 MSR/MRS 之前 */
    if ((raw & 0xFFFFF01F) == 0xD503201F) {
        insn->iclass = INSN_CLASS_SYSTEM;
        uint32_t crm = FIELD(raw, 11, 8);
        uint32_t op2_val = FIELD(raw, 7, 5);
        uint32_t hint_val = (crm << 3) | op2_val;

        switch (hint_val) {
        case 0x00: insn->opcode = OP_NOP;   break;
        case 0x01: insn->opcode = OP_YIELD; break;
        case 0x02: insn->opcode = OP_WFE;   break;
        case 0x03: insn->opcode = OP_WFI;   break;
        case 0x04: insn->opcode = OP_SEV;   break;
        case 0x05: insn->opcode = OP_SEVL;  break;
        case 0x19: insn->opcode = OP_PACIASP; break;
        case 0x1B: insn->opcode = OP_PACIBSP; break;
        case 0x1D: insn->opcode = OP_AUTIASP; break;
        case 0x1F: insn->opcode = OP_AUTIBSP; break;
        case 0x20: case 0x24: case 0x22: case 0x26:
            insn->opcode = OP_BTI;
            break;
        default:
            insn->opcode = OP_HINT;
            insn->imm = hint_val;
            break;
        }
        return ROSETTA_OK;
    }

    /* Memory barriers - 必须在 MSR/MRS 之前 */
    if ((raw & 0xFFFFF0FF) == 0xD50330BF) {
        insn->opcode = OP_DMB;
        insn->imm = FIELD(raw, 11, 8);
        return ROSETTA_OK;
    }
    if ((raw & 0xFFFFF0FF) == 0xD503309F) {
        insn->opcode = OP_DSB;
        insn->imm = FIELD(raw, 11, 8);
        return ROSETTA_OK;
    }
    if ((raw & 0xFFFFF0FF) == 0xD50330DF) {
        insn->opcode = OP_ISB;
        return ROSETTA_OK;
    }

    /* MSR/MRS 系统寄存器访问 */
    if (FIELD(raw, 31, 22) == 0x354) {
        insn->iclass = INSN_CLASS_SYSTEM;
        uint32_t l = BIT_AT(raw, 21);
        uint32_t op_sysreg = FIELD(raw, 20, 5);

        if (l) {
            insn->opcode = OP_MRS;
            insn->rd = FIELD(raw, 4, 0);
            insn->sysreg_id = (uint16_t)op_sysreg;
        } else {
            insn->opcode = OP_MSR;
            insn->rn = FIELD(raw, 4, 0);
            insn->sysreg_id = (uint16_t)op_sysreg;
        }
        return ROSETTA_OK;
    }

    (void)op0;
    (void)op1;
    return ROSETTA_ERR_DECODE;
}

/* ===== 数据处理 - 寄存器 ===== */

static rosetta_status_t decode_dp_reg(uint32_t raw, aarch64_insn_t *insn)
{
    insn->iclass = INSN_CLASS_DP_REG;
    insn->is64bit = SF(raw);

    uint32_t op0 = BIT_AT(raw, 30);
    uint32_t op1 = BIT_AT(raw, 28);

    insn->rd = FIELD(raw, 4, 0);
    insn->rn = FIELD(raw, 9, 5);
    insn->rm = FIELD(raw, 20, 16);

    if (op1 == 0) {
        /* Logical / Add-Sub shifted register */
        insn->shift = (shift_type_t)FIELD(raw, 23, 22);
        insn->shift_amount = FIELD(raw, 15, 10);

        if (BIT_AT(raw, 24) == 0) {
            /* Logical shifted register */
            uint32_t opc = FIELD(raw, 30, 29);
            bool N = BIT_AT(raw, 21);
            switch (opc) {
            case 0: insn->opcode = N ? OP_BIC : OP_AND; break;
            case 1: insn->opcode = N ? OP_ORN : OP_ORR; break;
            case 2: insn->opcode = N ? OP_EON : OP_EOR; break;
            case 3:
                insn->opcode = N ? OP_BICS : OP_ANDS;
                insn->sets_flags = true;
                break;
            }
        } else {
            /* Add/Sub shifted register */
            bool is_sub = BIT_AT(raw, 30);
            bool set_flags = BIT_AT(raw, 29);
            if (is_sub) {
                insn->opcode = set_flags ? OP_SUBS : OP_SUB;
            } else {
                insn->opcode = set_flags ? OP_ADDS : OP_ADD;
            }
            insn->sets_flags = set_flags;
        }
        return ROSETTA_OK;
    }

    /* Data processing (2 source) or (3 source) */
    if (op1 == 1 && FIELD(raw, 24, 21) == 0x8) {
        /* 3-source: MADD/MSUB */
        insn->ra = FIELD(raw, 14, 10);
        bool is_sub = BIT_AT(raw, 15);
        insn->opcode = is_sub ? OP_MSUB : OP_MADD;
        return ROSETTA_OK;
    }

    if (op1 == 1 && BIT_AT(raw, 24) == 0) {
        /* 2-source */
        uint32_t opcode2 = FIELD(raw, 15, 10);
        switch (opcode2) {
        case 0x02: insn->opcode = OP_UDIV; break;
        case 0x03: insn->opcode = OP_SDIV; break;
        case 0x08: insn->opcode = OP_LSL;  break;
        case 0x09: insn->opcode = OP_LSR;  break;
        case 0x0A: insn->opcode = OP_ASR;  break;
        case 0x0B: insn->opcode = OP_ROR;  break;
        default:   return ROSETTA_ERR_DECODE;
        }
        return ROSETTA_OK;
    }

    /* Conditional select */
    if (op1 == 0 && BIT_AT(raw, 24) == 1 && BIT_AT(raw, 21) == 0) {
        insn->cond = (aarch64_cond_t)FIELD(raw, 15, 12);
        uint32_t cs_op = (op0 << 1) | BIT_AT(raw, 10);
        switch (cs_op) {
        case 0: insn->opcode = OP_CSEL;  break;
        case 1: insn->opcode = OP_CSINC; break;
        case 2: insn->opcode = OP_CSINV; break;
        case 3: insn->opcode = OP_CSNEG; break;
        }
        return ROSETTA_OK;
    }

    return ROSETTA_ERR_DECODE;
}

/* ===== 加载/存储 ===== */

static rosetta_status_t decode_ldst(uint32_t raw, aarch64_insn_t *insn)
{
    insn->iclass = INSN_CLASS_LDST;

    uint32_t op0 = FIELD(raw, 31, 28);

    /* LDR (literal) */
    if ((op0 & 0x3) == 0 && FIELD(raw, 27, 24) == 0x3) {
        uint32_t opc = FIELD(raw, 31, 30);
        insn->opcode = OP_LDR_LIT;
        insn->rd = FIELD(raw, 4, 0);
        insn->imm = sign_extend(FIELD(raw, 23, 5), 19) << 2;
        insn->addr_mode = ADDR_LITERAL;
        insn->access_size = (opc == 0) ? 4 : 8;
        insn->is64bit = (opc != 0);
        return ROSETTA_OK;
    }

    /* Load/Store pair */
    if (FIELD(raw, 27, 25) == 0x5) {
        bool is_load = BIT_AT(raw, 22);
        uint32_t opc = FIELD(raw, 31, 30);
        uint32_t mode = FIELD(raw, 24, 23);

        insn->is_pair = true;
        insn->rd = FIELD(raw, 4, 0);
        insn->rt2 = FIELD(raw, 14, 10);
        insn->rn = FIELD(raw, 9, 5);
        insn->access_size = (opc == 0) ? 4 : 8;
        insn->is64bit = (opc != 0);

        int64_t imm7 = sign_extend(FIELD(raw, 21, 15), 7);
        insn->imm = imm7 * insn->access_size;

        switch (mode) {
        case 1: insn->addr_mode = ADDR_POST_INDEX; break;
        case 2: insn->addr_mode = ADDR_OFFSET;     break;
        case 3: insn->addr_mode = ADDR_PRE_INDEX;  break;
        default: return ROSETTA_ERR_DECODE;
        }

        if (is_load) {
            insn->opcode = (opc == 1 && BIT_AT(raw, 30)) ? OP_LDPSW : OP_LDP;
        } else {
            insn->opcode = OP_STP;
        }
        return ROSETTA_OK;
    }

    /* Load/Store register (unsigned offset) */
    if (FIELD(raw, 27, 24) == 0xE && BIT_AT(raw, 21) == 0) {
        uint32_t size = FIELD(raw, 31, 30);
        bool is_load = BIT_AT(raw, 22);
        uint32_t opc = FIELD(raw, 23, 22);
        uint32_t imm12 = FIELD(raw, 21, 10);

        insn->rd = FIELD(raw, 4, 0);
        insn->rn = FIELD(raw, 9, 5);
        insn->access_size = 1 << size;
        insn->imm = (int64_t)imm12 * insn->access_size;
        insn->addr_mode = ADDR_OFFSET;
        insn->is64bit = (size >= 3);

        if (is_load || (opc >> 1)) {
            switch (size) {
            case 0: insn->opcode = (opc >= 2) ? OP_LDRSB : OP_LDRB; break;
            case 1: insn->opcode = (opc >= 2) ? OP_LDRSH : OP_LDRH; break;
            case 2: insn->opcode = (opc >= 2) ? OP_LDRSW : OP_LDR;  break;
            case 3: insn->opcode = OP_LDR; break;
            }
            insn->is_signed = (opc >= 2);
        } else {
            switch (size) {
            case 0: insn->opcode = OP_STRB; break;
            case 1: insn->opcode = OP_STRH; break;
            case 2: case 3: insn->opcode = OP_STR; break;
            }
        }
        return ROSETTA_OK;
    }

    /* Load/Store register (immediate, pre/post-index) */
    if (FIELD(raw, 27, 24) == 0xC && BIT_AT(raw, 21) == 0) {
        uint32_t size = FIELD(raw, 31, 30);
        uint32_t opc = FIELD(raw, 23, 22);
        int64_t imm9 = sign_extend(FIELD(raw, 20, 12), 9);
        uint32_t idx_type = FIELD(raw, 11, 10);

        insn->rd = FIELD(raw, 4, 0);
        insn->rn = FIELD(raw, 9, 5);
        insn->imm = imm9;
        insn->access_size = 1 << size;
        insn->is64bit = (size >= 3);

        switch (idx_type) {
        case 0: insn->addr_mode = ADDR_OFFSET;     break;
        case 1: insn->addr_mode = ADDR_POST_INDEX;  break;
        case 3: insn->addr_mode = ADDR_PRE_INDEX;   break;
        default: return ROSETTA_ERR_DECODE;
        }

        bool is_load = (opc & 1) || (opc >> 1);
        if (is_load) {
            switch (size) {
            case 0: insn->opcode = (opc >= 2) ? OP_LDRSB : OP_LDRB; break;
            case 1: insn->opcode = (opc >= 2) ? OP_LDRSH : OP_LDRH; break;
            case 2: insn->opcode = (opc >= 2) ? OP_LDRSW : OP_LDR;  break;
            case 3: insn->opcode = OP_LDR; break;
            }
            insn->is_signed = (opc >= 2);
        } else {
            switch (size) {
            case 0: insn->opcode = OP_STRB; break;
            case 1: insn->opcode = OP_STRH; break;
            case 2: case 3: insn->opcode = OP_STR; break;
            }
        }
        return ROSETTA_OK;
    }

    return ROSETTA_ERR_DECODE;
}

/* ===== 主解码入口 ===== */

rosetta_status_t aarch64_decode(uint32_t raw, aarch64_insn_t *insn)
{
    memset(insn, 0, sizeof(*insn));
    insn->raw = raw;
    insn->opcode = OP_INVALID;

    /*
     * AArch64 顶层分类 (bits[28:25]):
     *   0000 = Reserved
     *   100x = Data Processing - Immediate
     *   101x = Branch, Exception, System
     *   x1x0 = Load/Store
     *   x101 = Data Processing - Register
     *   x111 = Data Processing - SIMD & FP
     */
    uint32_t op1 = FIELD(raw, 28, 25);

    if ((op1 & 0xE) == 0x8) {
        /* 100x: DP Immediate */
        return decode_dp_imm(raw, insn);
    }
    if ((op1 & 0xE) == 0xA) {
        /* 101x: Branch/System */
        return decode_branch(raw, insn);
    }
    if ((op1 & 0x5) == 0x4) {
        /* x1x0: Load/Store */
        return decode_ldst(raw, insn);
    }
    if ((op1 & 0x9) == 0x9 && (op1 & 0x6) == 0x4) {
        /* x101: DP Register (non-SIMD) */
        return decode_dp_reg(raw, insn);
    }
    if (op1 == 0x5 || op1 == 0xD) {
        return decode_dp_reg(raw, insn);
    }

    LOG_DEBUG("Unhandled instruction: 0x%08x (op1=%x)", raw, op1);
    return ROSETTA_ERR_DECODE;
}
