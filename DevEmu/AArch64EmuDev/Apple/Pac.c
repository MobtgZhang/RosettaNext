#include "Aarch64Emu/Pac.h"
#include "Aarch64Emu/Log.h"

/*
 * Pointer Authentication Code (PAC) 模拟
 *
 * PAC 使用 QARMA 块密码，在指针高位嵌入认证码。
 * macOS 广泛使用 PAC 进行安全保护：
 *   - PACIASP: 签名返回地址 (每个函数入口)
 *   - AUTIASP: 验证返回地址 (每个函数出口)
 *   - PACIA/AUTIA: 签名/验证指令指针
 *   - PACDA/AUTDA: 签名/验证数据指针
 *
 * 简化实现: 使用 SipHash 风格的轻量 MAC 替代完整 QARMA。
 * 生产环境应实现完整 QARMA 以保证兼容性。
 */

/* PAC 可用的位范围（假设 48 位 VA 空间）*/
#define PAC_BITS_START    48
#define PAC_BITS_END      55
#define PAC_MASK          0x007F800000000000ULL
#define VA_MASK           0x0000FFFFFFFFFFFFULL
#define TOP_BIT_MASK      0xFF80000000000000ULL

/*
 * 简化 PAC 计算（SipHash 风格）
 * 完整实现需要 QARMA5/QARMA3 块密码
 */
static uint64_t pac_hash(uint64_t key_lo, uint64_t key_hi,
                         uint64_t ptr, uint64_t context)
{
    uint64_t v0 = key_lo ^ 0x736f6d6570736575ULL;
    uint64_t v1 = key_hi ^ 0x646f72616e646f6dULL;
    uint64_t v2 = key_lo ^ 0x6c7967656e657261ULL;
    uint64_t v3 = key_hi ^ 0x7465646279746573ULL;

    v3 ^= ptr;
    v0 += v1; v2 += v3;
    v1 = (v1 << 13) | (v1 >> 51); v3 = (v3 << 16) | (v3 >> 48);
    v1 ^= v0; v3 ^= v2;
    v0 = (v0 << 32) | (v0 >> 32);
    v2 += v1; v0 += v3;
    v1 = (v1 << 17) | (v1 >> 47); v3 = (v3 << 21) | (v3 >> 43);
    v1 ^= v2; v3 ^= v0;
    v2 = (v2 << 32) | (v2 >> 32);
    v0 ^= ptr;

    v3 ^= context;
    v0 += v1; v2 += v3;
    v1 = (v1 << 13) | (v1 >> 51); v3 = (v3 << 16) | (v3 >> 48);
    v1 ^= v0; v3 ^= v2;
    v0 = (v0 << 32) | (v0 >> 32);
    v0 ^= context;

    return v0 ^ v1 ^ v2 ^ v3;
}

static void get_pac_key(const cpu_state_t *cpu, pac_key_t key,
                        uint64_t *lo, uint64_t *hi)
{
    switch (key) {
    case PAC_KEY_IA: *lo = cpu->pac_keys.ia_lo; *hi = cpu->pac_keys.ia_hi; break;
    case PAC_KEY_IB: *lo = cpu->pac_keys.ib_lo; *hi = cpu->pac_keys.ib_hi; break;
    case PAC_KEY_DA: *lo = cpu->pac_keys.da_lo; *hi = cpu->pac_keys.da_hi; break;
    case PAC_KEY_DB: *lo = cpu->pac_keys.db_lo; *hi = cpu->pac_keys.db_hi; break;
    case PAC_KEY_GA: *lo = cpu->pac_keys.ga_lo; *hi = cpu->pac_keys.ga_hi; break;
    }
}

uint64_t pac_compute(cpu_state_t *cpu, uint64_t ptr, uint64_t context,
                     pac_key_t key)
{
    uint64_t key_lo = 0, key_hi = 0;
    get_pac_key(cpu, key, &key_lo, &key_hi);

    uint64_t hash = pac_hash(key_lo, key_hi, ptr & VA_MASK, context);
    return (hash >> PAC_BITS_START) & (PAC_MASK >> PAC_BITS_START);
}

uint64_t pac_sign(cpu_state_t *cpu, uint64_t ptr, uint64_t context,
                  pac_key_t key)
{
    /* 如果指针已签名（高位不全0/1），返回错误码 */
    uint64_t top = ptr & TOP_BIT_MASK;
    if (top != 0 && top != TOP_BIT_MASK) {
        LOG_WARN("PAC: signing already-signed pointer 0x%lx", ptr);
    }

    uint64_t pac_val = pac_compute(cpu, ptr, context, key);
    uint64_t signed_ptr = (ptr & ~PAC_MASK) | (pac_val << PAC_BITS_START);

    /* 保持高位扩展 */
    if (ptr >> 63)
        signed_ptr |= TOP_BIT_MASK;

    return signed_ptr;
}

uint64_t pac_auth(cpu_state_t *cpu, uint64_t ptr, uint64_t context,
                  pac_key_t key)
{
    uint64_t stored_pac = (ptr & PAC_MASK) >> PAC_BITS_START;
    uint64_t expected_pac = pac_compute(cpu, ptr, context, key);

    /* 剥离 PAC 恢复原指针 */
    uint64_t restored = ptr & ~PAC_MASK;
    if (ptr >> 63)
        restored |= PAC_MASK;

    if (stored_pac != expected_pac) {
        LOG_ERROR("PAC: authentication failed! ptr=0x%lx expected=%lx got=%lx",
                  ptr, expected_pac, stored_pac);
        /* 注入错误码到高位，触发后续的内存访问异常 */
        return restored | (1ULL << 62);
    }

    return restored;
}

uint64_t pac_strip(uint64_t ptr)
{
    uint64_t stripped = ptr & ~PAC_MASK;
    if (ptr >> 63)
        stripped |= PAC_MASK;
    return stripped;
}
