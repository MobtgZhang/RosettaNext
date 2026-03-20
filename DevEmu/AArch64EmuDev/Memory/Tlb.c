#include "Aarch64Emu/Tlb.h"
#include "Aarch64Emu/Log.h"
#include <string.h>

void tlb_init(tlb_t *tlb)
{
    memset(tlb, 0, sizeof(*tlb));
}

void tlb_flush(tlb_t *tlb)
{
    for (int s = 0; s < TLB_SETS; s++)
        for (int w = 0; w < TLB_WAYS; w++)
            tlb->entries[s][w].valid = false;
    LOG_DEBUG("TLB flushed (hits=%lu misses=%lu)", tlb->hits, tlb->misses);
}

void tlb_flush_asid(tlb_t *tlb, uint8_t asid)
{
    for (int s = 0; s < TLB_SETS; s++)
        for (int w = 0; w < TLB_WAYS; w++)
            if (tlb->entries[s][w].valid && tlb->entries[s][w].asid == asid)
                tlb->entries[s][w].valid = false;
}

void tlb_flush_va(tlb_t *tlb, guest_addr_t va)
{
    uint64_t vpn = va >> ROSETTA_PAGE_SHIFT;
    unsigned set = vpn % TLB_SETS;
    for (int w = 0; w < TLB_WAYS; w++)
        if (tlb->entries[set][w].valid && tlb->entries[set][w].va_tag == (va & ROSETTA_PAGE_MASK))
            tlb->entries[set][w].valid = false;
}

phys_addr_t tlb_lookup(tlb_t *tlb, guest_addr_t va, uint8_t asid)
{
    uint64_t vpn = va >> ROSETTA_PAGE_SHIFT;
    unsigned set = vpn % TLB_SETS;
    guest_addr_t tag = va & ROSETTA_PAGE_MASK;

    for (int w = 0; w < TLB_WAYS; w++) {
        tlb_entry_t *e = &tlb->entries[set][w];
        if (e->valid && e->va_tag == tag && e->asid == asid) {
            tlb->hits++;
            return e->pa | (va & ~ROSETTA_PAGE_MASK);
        }
    }

    tlb->misses++;
    return (phys_addr_t)-1;
}

void tlb_insert(tlb_t *tlb, guest_addr_t va, phys_addr_t pa,
                uint8_t asid, uint8_t permissions)
{
    uint64_t vpn = va >> ROSETTA_PAGE_SHIFT;
    unsigned set = vpn % TLB_SETS;

    /* 寻找空位或用轮转策略替换 */
    int way = -1;
    for (int w = 0; w < TLB_WAYS; w++) {
        if (!tlb->entries[set][w].valid) {
            way = w;
            break;
        }
    }
    if (way < 0) {
        /* 简单 FIFO 替换 - 基于 miss 计数 */
        way = (int)(tlb->misses % TLB_WAYS);
    }

    tlb_entry_t *e = &tlb->entries[set][way];
    e->va_tag = va & ROSETTA_PAGE_MASK;
    e->pa = pa & ROSETTA_PAGE_MASK;
    e->asid = asid;
    e->permissions = permissions;
    e->valid = true;
}

void tlb_dump_stats(const tlb_t *tlb)
{
    uint64_t total = tlb->hits + tlb->misses;
    double hit_rate = total > 0 ? 100.0 * tlb->hits / total : 0.0;
    LOG_INFO("TLB: hits=%lu misses=%lu total=%lu hit_rate=%.1f%%",
             tlb->hits, tlb->misses, total, hit_rate);
    (void)hit_rate;
}
