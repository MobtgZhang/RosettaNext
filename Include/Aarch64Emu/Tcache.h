#ifndef AARCH64_EMU_TCACHE_H
#define AARCH64_EMU_TCACHE_H

#include "Aarch64Emu/Types.h"
#include "Aarch64Emu/Hash.h"

/*
 * 翻译缓存 (Translation Cache)
 *
 * 管理已翻译的代码块：
 *   - guest_pc -> 已翻译宿主机代码的映射
 *   - JIT 代码缓冲区的分配（mmap RWX）
 *   - 缓存失效
 */

#define TCACHE_DEFAULT_SIZE  (64 * 1024 * 1024)  /* 64MB 代码缓冲区 */

typedef struct tc_entry {
    guest_addr_t guest_pc;
    void        *host_code;
    size_t       host_code_size;
    uint32_t     guest_insn_count;
    uint64_t     exec_count;
} tc_entry_t;

typedef struct tcache {
    uint8_t      *code_buffer;
    size_t        code_buffer_size;
    size_t        code_used;

    hash_table_t  lookup;
    tc_entry_t   *entries;
    size_t        num_entries;
    size_t        max_entries;
} tcache_t;

rosetta_status_t tcache_init(tcache_t *tc, size_t buffer_size);
void             tcache_destroy(tcache_t *tc);

/* 查找已翻译的代码块 */
tc_entry_t *tcache_lookup(tcache_t *tc, guest_addr_t guest_pc);

/* 分配代码空间并注册新条目 */
void *tcache_alloc_code(tcache_t *tc, size_t size);
rosetta_status_t tcache_insert(tcache_t *tc, guest_addr_t guest_pc,
                               void *host_code, size_t code_size,
                               uint32_t guest_insn_count);

/* 使指定地址范围的缓存失效 */
void tcache_invalidate(tcache_t *tc, guest_addr_t start, size_t size);
void tcache_flush_all(tcache_t *tc);

/* 统计信息 */
void tcache_dump_stats(const tcache_t *tc);

#endif /* AARCH64_EMU_TCACHE_H */
