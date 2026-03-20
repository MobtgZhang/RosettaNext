#ifndef AARCH64_EMU_PAC_H
#define AARCH64_EMU_PAC_H

#include "Aarch64Emu/Types.h"
#include "Aarch64Emu/CpuState.h"

/*
 * Pointer Authentication Code (PAC) 模拟
 *
 * macOS 内核和用户态广泛使用 PAC 进行栈保护和指针完整性验证。
 * 必须正确模拟 PACIA/AUTIA 等指令，否则内核会因非法地址崩溃。
 *
 * PAC 使用 QARMA 块密码生成认证码，嵌入指针高位。
 */

typedef enum {
    PAC_KEY_IA,  /* Instruction A */
    PAC_KEY_IB,  /* Instruction B */
    PAC_KEY_DA,  /* Data A */
    PAC_KEY_DB,  /* Data B */
    PAC_KEY_GA,  /* Generic */
} pac_key_t;

/* 计算 PAC */
uint64_t pac_compute(cpu_state_t *cpu, uint64_t ptr, uint64_t context,
                     pac_key_t key);

/* 签名指针 (PACIA, PACDA 等) */
uint64_t pac_sign(cpu_state_t *cpu, uint64_t ptr, uint64_t context,
                  pac_key_t key);

/* 验证指针 (AUTIA, AUTDA 等) */
uint64_t pac_auth(cpu_state_t *cpu, uint64_t ptr, uint64_t context,
                  pac_key_t key);

/* 剥离 PAC (XPACI, XPACD) */
uint64_t pac_strip(uint64_t ptr);

#endif /* AARCH64_EMU_PAC_H */
