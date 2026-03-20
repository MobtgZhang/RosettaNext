#ifndef AARCH64_EMU_HASH_H
#define AARCH64_EMU_HASH_H

#include "Aarch64Emu/Types.h"

/*
 * 开放寻址哈希表，用于翻译缓存的 guest_pc -> host_code 映射。
 * 性能关键路径，使用 2 的幂大小 + 线性探测。
 */

typedef struct hash_entry {
    uint64_t key;
    void    *value;
    bool     occupied;
} hash_entry_t;

typedef struct hash_table {
    hash_entry_t *entries;
    size_t        capacity;
    size_t        count;
    size_t        mask;
} hash_table_t;

rosetta_status_t hash_table_init(hash_table_t *ht, size_t initial_capacity);
void             hash_table_destroy(hash_table_t *ht);
rosetta_status_t hash_table_put(hash_table_t *ht, uint64_t key, void *value);
void            *hash_table_get(hash_table_t *ht, uint64_t key);
bool             hash_table_remove(hash_table_t *ht, uint64_t key);
void             hash_table_clear(hash_table_t *ht);

#endif /* AARCH64_EMU_HASH_H */
