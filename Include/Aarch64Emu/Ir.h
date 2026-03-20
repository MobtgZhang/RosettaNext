#ifndef AARCH64_EMU_IR_H
#define AARCH64_EMU_IR_H

#include "Aarch64Emu/Types.h"

/*
 * 平台无关中间表示 (IR)
 *
 * 设计原则：
 *   - 三地址码 (dst = src1 op src2)
 *   - SSA 风格的临时变量
 *   - 与宿主机架构无关
 *   - 足够低级以支持高效代码生成
 */

#define IR_MAX_OPS_PER_BLOCK  4096
#define IR_MAX_TEMPS          512

/* IR 操作码 */
typedef enum {
    IR_NOP = 0,

    /* 数据移动 */
    IR_MOV,            /* dst = src1 */
    IR_MOVI,           /* dst = imm */

    /* 算术 */
    IR_ADD,            /* dst = src1 + src2 */
    IR_ADDI,           /* dst = src1 + imm */
    IR_SUB,            /* dst = src1 - src2 */
    IR_SUBI,           /* dst = src1 - imm */
    IR_MUL,            /* dst = src1 * src2 */
    IR_SMULH,          /* dst = (src1 * src2) >> 64 (signed) */
    IR_UMULH,          /* dst = (src1 * src2) >> 64 (unsigned) */
    IR_SDIV,           /* dst = src1 / src2 (signed) */
    IR_UDIV,           /* dst = src1 / src2 (unsigned) */

    /* 逻辑 */
    IR_AND,
    IR_ANDI,
    IR_OR,
    IR_ORI,
    IR_XOR,
    IR_XORI,
    IR_NOT,

    /* 移位 */
    IR_SHL,            /* 逻辑左移 */
    IR_SHLI,
    IR_SHR,            /* 逻辑右移 */
    IR_SHRI,
    IR_SAR,            /* 算术右移 */
    IR_SARI,
    IR_ROR_OP,         /* 循环右移 */

    /* 位操作 */
    IR_CLZ_OP,         /* 前导零计数 */
    IR_CLS_OP,         /* 前导符号位计数 */
    IR_RBIT_OP,        /* 位翻转 */
    IR_REV_OP,         /* 字节反转 */
    IR_BFEXT,          /* 位域提取 dst = (src >> lsb) & mask */
    IR_BFINS,          /* 位域插入 */

    /* 扩展 */
    IR_SEXT8,          /* 符号扩展 byte  -> 64bit */
    IR_SEXT16,         /* 符号扩展 half  -> 64bit */
    IR_SEXT32,         /* 符号扩展 word  -> 64bit */
    IR_ZEXT8,          /* 零扩展 byte  -> 64bit */
    IR_ZEXT16,         /* 零扩展 half  -> 64bit */
    IR_ZEXT32,         /* 零扩展 word  -> 64bit */
    IR_TRUNC32,        /* 截断为 32 bit */

    /* 比较与条件 */
    IR_CMP,            /* 设置标志 src1 - src2 */
    IR_CMPI,           /* 设置标志 src1 - imm */
    IR_TEST,           /* 设置标志 src1 & src2 */
    IR_CSEL_OP,        /* dst = cond ? src1 : src2 */

    /* 标志操作 */
    IR_SET_FLAGS,      /* 根据结果设置 NZCV */
    IR_GET_FLAG_N,
    IR_GET_FLAG_Z,
    IR_GET_FLAG_C,
    IR_GET_FLAG_V,

    /* 内存访问 */
    IR_LOAD8,          /* dst = *(uint8_t*)addr */
    IR_LOAD16,
    IR_LOAD32,
    IR_LOAD64,
    IR_LOADS8,         /* 带符号扩展的加载 */
    IR_LOADS16,
    IR_LOADS32,
    IR_STORE8,         /* *(uint8_t*)addr = src */
    IR_STORE16,
    IR_STORE32,
    IR_STORE64,

    /* 内存屏障 */
    IR_FENCE_R,        /* 读屏障 */
    IR_FENCE_W,        /* 写屏障 */
    IR_FENCE_RW,       /* 读写屏障 */

    /* 控制流 */
    IR_BR,             /* 无条件跳转到 IR 标签 */
    IR_BR_COND,        /* 条件跳转 */
    IR_CALL,           /* 调用辅助函数 */
    IR_RET_OP,         /* 返回到执行循环 */
    IR_EXIT,           /* 退出当前翻译块 */
    IR_EXIT_COND,      /* 条件退出 */

    /* 特殊 */
    IR_READ_CPU,       /* 读取 CPU 状态字段 */
    IR_WRITE_CPU,      /* 写入 CPU 状态字段 */
    IR_HELPER_CALL,    /* 调用 C 辅助函数 */
    IR_LABEL,          /* IR 内部标签 */

    IR_OP_COUNT,
} ir_opcode_t;

/* IR 操作数类型 */
typedef enum {
    IR_OPERAND_NONE = 0,
    IR_OPERAND_TEMP,       /* 临时变量 */
    IR_OPERAND_IMM,        /* 立即数 */
    IR_OPERAND_LABEL,      /* 标签 */
    IR_OPERAND_CPU_FIELD,  /* CPU 状态偏移 */
    IR_OPERAND_HELPER,     /* C 函数指针 */
} ir_operand_type_t;

/* IR 操作数 */
typedef struct {
    ir_operand_type_t type;
    union {
        uint16_t temp_id;
        int64_t  imm;
        uint16_t label_id;
        uint32_t cpu_offset;
        void    *helper_fn;
    };
} ir_operand_t;

/* 单条 IR 操作 */
typedef struct {
    ir_opcode_t  opcode;
    ir_operand_t dst;
    ir_operand_t src1;
    ir_operand_t src2;
    uint8_t      width;       /* 操作宽度: 32 或 64 */
    uint16_t     guest_insn;  /* 对应的 guest 指令索引 */
} ir_op_t;

/* IR 基本块 */
typedef struct {
    ir_op_t  ops[IR_MAX_OPS_PER_BLOCK];
    uint32_t num_ops;
    uint16_t next_temp;
    uint16_t next_label;

    guest_addr_t guest_pc_start;
    guest_addr_t guest_pc_end;
    uint32_t     guest_insn_count;
} ir_block_t;

/* IR 构造 API */
void        ir_block_init(ir_block_t *blk, guest_addr_t pc);
void        ir_block_reset(ir_block_t *blk);
ir_operand_t ir_temp_new(ir_block_t *blk);
ir_operand_t ir_imm(int64_t val);
ir_operand_t ir_label_new(ir_block_t *blk);
ir_operand_t ir_cpu_field(uint32_t offset);

rosetta_status_t ir_emit(ir_block_t *blk, ir_opcode_t op, ir_operand_t dst,
                         ir_operand_t src1, ir_operand_t src2, uint8_t width);
rosetta_status_t ir_emit_label(ir_block_t *blk, ir_operand_t label);

const char *ir_opcode_name(ir_opcode_t op);
void        ir_block_dump(const ir_block_t *blk);

#endif /* AARCH64_EMU_IR_H */
