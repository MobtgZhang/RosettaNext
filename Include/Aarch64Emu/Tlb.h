#ifndef AARCH64_EMU_TLB_H
#define AARCH64_EMU_TLB_H

#include "Aarch64Emu/Types.h"

/*
 * 软件 TLB (Translation Lookaside Buffer)
 *
 * 缓存 VA -> PA 映射以避免每次访存都做页表遍历。
 * 使用直接映射 + 组相联结构。
 */

#define TLB_SIZE        4096
#define TLB_WAYS        4
#define TLB_SETS        (TLB_SIZE / TLB_WAYS)

typedef struct tlb_entry {
    guest_addr_t va_tag;
    phys_addr_t  pa;
    uint8_t      asid;
    uint8_t      permissions;  /* R/W/X 位 */
    bool         valid;
} tlb_entry_t;

typedef struct tlb {
    tlb_entry_t entries[TLB_SETS][TLB_WAYS];
    uint64_t    hits;
    uint64_t    misses;
} tlb_t;

void         tlb_init(tlb_t *tlb);
void         tlb_flush(tlb_t *tlb);
void         tlb_flush_asid(tlb_t *tlb, uint8_t asid);
void         tlb_flush_va(tlb_t *tlb, guest_addr_t va);

/* 查找返回 PA，未命中返回 (phys_addr_t)-1 */
phys_addr_t  tlb_lookup(tlb_t *tlb, guest_addr_t va, uint8_t asid);
void         tlb_insert(tlb_t *tlb, guest_addr_t va, phys_addr_t pa,
                         uint8_t asid, uint8_t permissions);

void         tlb_dump_stats(const tlb_t *tlb);

#endif /* AARCH64_EMU_TLB_H */
