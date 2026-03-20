#ifndef AARCH64_EMU_TYPES_H
#define AARCH64_EMU_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef uint64_t guest_addr_t;
typedef uint64_t host_addr_t;
typedef uint64_t phys_addr_t;

typedef enum {
    ROSETTA_OK = 0,
    ROSETTA_ERR_NOMEM,
    ROSETTA_ERR_DECODE,
    ROSETTA_ERR_TRANSLATE,
    ROSETTA_ERR_CODEGEN,
    ROSETTA_ERR_MMU_FAULT,
    ROSETTA_ERR_DEVICE,
    ROSETTA_ERR_UNIMPL,
    ROSETTA_ERR_INVALID,
    ROSETTA_ERR_IO,
} rosetta_status_t;

typedef enum {
    ARCH_X86_64 = 0,
    ARCH_AARCH64,
    ARCH_LOONG64,
    ARCH_RISCV64,
    ARCH_COUNT,
} host_arch_t;

#if defined(ROSETTA_HOST_X86_64)
    #define ROSETTA_CURRENT_ARCH ARCH_X86_64
#elif defined(ROSETTA_HOST_AARCH64)
    #define ROSETTA_CURRENT_ARCH ARCH_AARCH64
#elif defined(ROSETTA_HOST_LOONG64)
    #define ROSETTA_CURRENT_ARCH ARCH_LOONG64
#elif defined(ROSETTA_HOST_RISCV64)
    #define ROSETTA_CURRENT_ARCH ARCH_RISCV64
#endif

#define ROSETTA_PAGE_SIZE   4096
#define ROSETTA_PAGE_SHIFT  12
#define ROSETTA_PAGE_MASK   (~((uint64_t)ROSETTA_PAGE_SIZE - 1))

#define ARRAY_SIZE(a)       (sizeof(a) / sizeof((a)[0]))
#define ALIGN_UP(x, a)      (((x) + (a) - 1) & ~((a) - 1))
#define ALIGN_DOWN(x, a)    ((x) & ~((a) - 1))
#define BIT(n)              (1ULL << (n))
#define BITS(x, hi, lo)     (((x) >> (lo)) & ((1ULL << ((hi) - (lo) + 1)) - 1))
#define SIGN_EXTEND(x, b)   ((int64_t)((x) << (64 - (b))) >> (64 - (b)))

#endif /* AARCH64_EMU_TYPES_H */
