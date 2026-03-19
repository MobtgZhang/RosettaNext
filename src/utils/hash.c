#include "rosetta/hash.h"
#include <stdlib.h>
#include <string.h>

static uint64_t hash_key(uint64_t key)
{
    key ^= key >> 33;
    key *= 0xff51afd7ed558ccdULL;
    key ^= key >> 33;
    key *= 0xc4ceb9fe1a85ec53ULL;
    key ^= key >> 33;
    return key;
}

rosetta_status_t hash_table_init(hash_table_t *ht, size_t initial_capacity)
{
    if (initial_capacity == 0)
        initial_capacity = 1024;

    /* 向上取到 2 的幂 */
    size_t cap = 1;
    while (cap < initial_capacity)
        cap <<= 1;

    ht->entries = calloc(cap, sizeof(hash_entry_t));
    if (!ht->entries)
        return ROSETTA_ERR_NOMEM;

    ht->capacity = cap;
    ht->count = 0;
    ht->mask = cap - 1;
    return ROSETTA_OK;
}

void hash_table_destroy(hash_table_t *ht)
{
    free(ht->entries);
    memset(ht, 0, sizeof(*ht));
}

static rosetta_status_t hash_table_grow(hash_table_t *ht)
{
    size_t new_cap = ht->capacity * 2;
    hash_entry_t *new_entries = calloc(new_cap, sizeof(hash_entry_t));
    if (!new_entries)
        return ROSETTA_ERR_NOMEM;

    size_t new_mask = new_cap - 1;
    for (size_t i = 0; i < ht->capacity; i++) {
        if (!ht->entries[i].occupied)
            continue;
        uint64_t idx = hash_key(ht->entries[i].key) & new_mask;
        while (new_entries[idx].occupied)
            idx = (idx + 1) & new_mask;
        new_entries[idx] = ht->entries[i];
    }

    free(ht->entries);
    ht->entries = new_entries;
    ht->capacity = new_cap;
    ht->mask = new_mask;
    return ROSETTA_OK;
}

rosetta_status_t hash_table_put(hash_table_t *ht, uint64_t key, void *value)
{
    if (ht->count * 4 >= ht->capacity * 3) {
        rosetta_status_t st = hash_table_grow(ht);
        if (st != ROSETTA_OK)
            return st;
    }

    uint64_t idx = hash_key(key) & ht->mask;
    while (ht->entries[idx].occupied) {
        if (ht->entries[idx].key == key) {
            ht->entries[idx].value = value;
            return ROSETTA_OK;
        }
        idx = (idx + 1) & ht->mask;
    }

    ht->entries[idx].key = key;
    ht->entries[idx].value = value;
    ht->entries[idx].occupied = true;
    ht->count++;
    return ROSETTA_OK;
}

void *hash_table_get(hash_table_t *ht, uint64_t key)
{
    uint64_t idx = hash_key(key) & ht->mask;
    while (ht->entries[idx].occupied) {
        if (ht->entries[idx].key == key)
            return ht->entries[idx].value;
        idx = (idx + 1) & ht->mask;
    }
    return NULL;
}

bool hash_table_remove(hash_table_t *ht, uint64_t key)
{
    uint64_t idx = hash_key(key) & ht->mask;
    while (ht->entries[idx].occupied) {
        if (ht->entries[idx].key == key) {
            ht->entries[idx].occupied = false;
            ht->count--;

            /* 重新散列后续冲突项 */
            uint64_t next = (idx + 1) & ht->mask;
            while (ht->entries[next].occupied) {
                hash_entry_t tmp = ht->entries[next];
                ht->entries[next].occupied = false;
                ht->count--;
                hash_table_put(ht, tmp.key, tmp.value);
                next = (next + 1) & ht->mask;
            }
            return true;
        }
        idx = (idx + 1) & ht->mask;
    }
    return false;
}

void hash_table_clear(hash_table_t *ht)
{
    memset(ht->entries, 0, ht->capacity * sizeof(hash_entry_t));
    ht->count = 0;
}
