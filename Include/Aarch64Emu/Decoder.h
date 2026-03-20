#ifndef AARCH64_EMU_DECODER_H
#define AARCH64_EMU_DECODER_H

#include "Aarch64Emu/Types.h"

/* AArch64 指令分类 */
typedef enum {
    INSN_CLASS_UNKNOWN = 0,

    /* 数据处理 - 立即数 */
    INSN_CLASS_DP_IMM,
    /* 数据处理 - 寄存器 */
    INSN_CLASS_DP_REG,
    /* 分支与系统 */
    INSN_CLASS_BRANCH,
    /* 加载/存储 */
    INSN_CLASS_LDST,
    /* SIMD/FP */
    INSN_CLASS_SIMD_FP,
    /* 系统指令 */
    INSN_CLASS_SYSTEM,
} insn_class_t;

/* AArch64 操作码 */
typedef enum {
    OP_INVALID = 0,

    /* 算术 */
    OP_ADD, OP_ADDS, OP_SUB, OP_SUBS,
    OP_ADC, OP_ADCS, OP_SBC, OP_SBCS,
    OP_NEG, OP_NEGS,

    /* 逻辑 */
    OP_AND, OP_ANDS, OP_ORR, OP_ORN,
    OP_EOR, OP_EON, OP_BIC, OP_BICS,
    OP_TST,

    /* 移位 */
    OP_LSL, OP_LSR, OP_ASR, OP_ROR,

    /* 移动 */
    OP_MOV, OP_MOVZ, OP_MOVN, OP_MOVK,

    /* 位域 */
    OP_BFM, OP_SBFM, OP_UBFM,
    OP_EXTR,

    /* 乘除 */
    OP_MUL, OP_MADD, OP_MSUB,
    OP_SMULL, OP_UMULL,
    OP_SMULH, OP_UMULH,
    OP_SDIV, OP_UDIV,

    /* 比较 */
    OP_CMP, OP_CMN, OP_CCMP, OP_CCMN,
    OP_CSEL, OP_CSINC, OP_CSINV, OP_CSNEG,
    OP_CSET, OP_CSETM,

    /* 位操作 */
    OP_CLZ, OP_CLS, OP_RBIT, OP_REV,
    OP_REV16, OP_REV32,

    /* 地址计算 */
    OP_ADR, OP_ADRP,

    /* 分支 */
    OP_B, OP_BL, OP_BR, OP_BLR, OP_RET,
    OP_B_COND,
    OP_CBZ, OP_CBNZ,
    OP_TBZ, OP_TBNZ,

    /* 加载 */
    OP_LDR, OP_LDRB, OP_LDRH, OP_LDRSB, OP_LDRSH, OP_LDRSW,
    OP_LDP, OP_LDPSW,
    OP_LDAR, OP_LDAXR, OP_LDXR,
    OP_LDR_LIT,

    /* 存储 */
    OP_STR, OP_STRB, OP_STRH,
    OP_STP,
    OP_STLR, OP_STXR, OP_STLXR,

    /* 系统 */
    OP_SVC, OP_HVC, OP_SMC,
    OP_MSR, OP_MRS,
    OP_NOP, OP_WFI, OP_WFE, OP_SEV, OP_SEVL,
    OP_ISB, OP_DSB, OP_DMB,
    OP_CLREX,
    OP_YIELD,
    OP_HINT,

    /* PAC (Pointer Authentication) */
    OP_PACIA, OP_PACIB, OP_PACDA, OP_PACDB,
    OP_AUTIA, OP_AUTIB, OP_AUTDA, OP_AUTDB,
    OP_PACIASP, OP_PACIBSP,
    OP_AUTIASP, OP_AUTIBSP,
    OP_XPACI, OP_XPACD,
    OP_RETAA, OP_RETAB,

    /* BTI */
    OP_BTI,

    OP_COUNT,
} aarch64_opcode_t;

/* 条件码 */
typedef enum {
    COND_EQ = 0,  COND_NE = 1,
    COND_CS = 2,  COND_CC = 3,
    COND_MI = 4,  COND_PL = 5,
    COND_VS = 6,  COND_VC = 7,
    COND_HI = 8,  COND_LS = 9,
    COND_GE = 10, COND_LT = 11,
    COND_GT = 12, COND_LE = 13,
    COND_AL = 14, COND_NV = 15,
} aarch64_cond_t;

/* 移位类型 */
typedef enum {
    SHIFT_LSL = 0,
    SHIFT_LSR = 1,
    SHIFT_ASR = 2,
    SHIFT_ROR = 3,
} shift_type_t;

/* 扩展类型 */
typedef enum {
    EXTEND_UXTB = 0,
    EXTEND_UXTH = 1,
    EXTEND_UXTW = 2,
    EXTEND_UXTX = 3,
    EXTEND_SXTB = 4,
    EXTEND_SXTH = 5,
    EXTEND_SXTW = 6,
    EXTEND_SXTX = 7,
} extend_type_t;

/* 寻址模式 */
typedef enum {
    ADDR_OFFSET,       /* [base, #imm] */
    ADDR_PRE_INDEX,    /* [base, #imm]! */
    ADDR_POST_INDEX,   /* [base], #imm */
    ADDR_REG_OFFSET,   /* [base, Xm{, extend}] */
    ADDR_LITERAL,      /* PC-relative literal */
} addr_mode_t;

/* 解码后的指令 */
typedef struct {
    uint32_t        raw;
    aarch64_opcode_t opcode;
    insn_class_t    iclass;
    bool            is64bit;      /* 操作 64 位(X) 还是 32 位(W) */

    /* 寄存器操作数 (5-bit 编码, 0~30=xN, 31=XZR/SP) */
    uint8_t         rd;
    uint8_t         rn;
    uint8_t         rm;
    uint8_t         ra;           /* 第四操作数（MADD 等）*/

    /* 立即数 */
    int64_t         imm;
    uint32_t        imm2;         /* 第二立即数（MOVK hw, BFM 等）*/

    /* 移位/扩展 */
    shift_type_t    shift;
    uint8_t         shift_amount;
    extend_type_t   extend;

    /* 条件 */
    aarch64_cond_t  cond;

    /* 加载/存储 */
    addr_mode_t     addr_mode;
    uint8_t         access_size;  /* 访问字节数: 1/2/4/8/16 */
    bool            is_signed;
    bool            is_pair;      /* LDP/STP */
    uint8_t         rt2;          /* 第二寄存器 (pair) */

    /* 系统寄存器 (MSR/MRS) */
    uint16_t        sysreg_id;

    /* 标志 */
    bool            sets_flags;
} aarch64_insn_t;

rosetta_status_t aarch64_decode(uint32_t raw, aarch64_insn_t *insn);
const char      *aarch64_opcode_name(aarch64_opcode_t op);
const char      *aarch64_cond_name(aarch64_cond_t cond);

#endif /* AARCH64_EMU_DECODER_H */
