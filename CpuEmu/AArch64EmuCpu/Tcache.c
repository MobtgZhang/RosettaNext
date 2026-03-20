#include "Aarch64Emu/Tcache.h"
#include "Aarch64Emu/Log.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#ifdef __linux__
#include <sys/mman.h>
#endif

#define MAX_TC_ENTRIES  65536

rosetta_status_t tcache_init(tcache_t *tc, size_t buffer_size)
{
    memset(tc, 0, sizeof(*tc));

    if (buffer_size == 0)
        buffer_size = TCACHE_DEFAULT_SIZE;

#ifdef __linux__
    tc->code_buffer = mmap(NULL, buffer_size,
                           PROT_READ | PROT_WRITE | PROT_EXEC,
                           MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (tc->code_buffer == MAP_FAILED) {
        LOG_ERROR("Failed to mmap code buffer (%zu bytes)", buffer_size);
        return ROSETTA_ERR_NOMEM;
    }
#else
    tc->code_buffer = malloc(buffer_size);
    if (!tc->code_buffer)
        return ROSETTA_ERR_NOMEM;
#endif

    tc->code_buffer_size = buffer_size;
    tc->code_used = 0;

    tc->entries = calloc(MAX_TC_ENTRIES, sizeof(tc_entry_t));
    if (!tc->entries) {
        tcache_destroy(tc);
        return ROSETTA_ERR_NOMEM;
    }
    tc->max_entries = MAX_TC_ENTRIES;

    rosetta_status_t st = hash_table_init(&tc->lookup, 8192);
    if (st != ROSETTA_OK) {
        tcache_destroy(tc);
        return st;
    }

    LOG_INFO("Translation cache initialized: %zuMB code buffer",
             buffer_size / (1024 * 1024));
    return ROSETTA_OK;
}

void tcache_destroy(tcache_t *tc)
{
    if (tc->code_buffer) {
#ifdef __linux__
        munmap(tc->code_buffer, tc->code_buffer_size);
#else
        free(tc->code_buffer);
#endif
    }
    free(tc->entries);
    hash_table_destroy(&tc->lookup);
    memset(tc, 0, sizeof(*tc));
}

tc_entry_t *tcache_lookup(tcache_t *tc, guest_addr_t guest_pc)
{
    return (tc_entry_t *)hash_table_get(&tc->lookup, guest_pc);
}

void *tcache_alloc_code(tcache_t *tc, size_t size)
{
    size = (size + 15) & ~15;  /* 16 字节对齐 */

    if (tc->code_used + size > tc->code_buffer_size) {
        LOG_WARN("Translation cache full, flushing");
        tcache_flush_all(tc);
    }

    void *ptr = tc->code_buffer + tc->code_used;
    tc->code_used += size;
    return ptr;
}

rosetta_status_t tcache_insert(tcache_t *tc, guest_addr_t guest_pc,
                               void *host_code, size_t code_size,
                               uint32_t guest_insn_count)
{
    if (tc->num_entries >= tc->max_entries) {
        LOG_WARN("Translation cache entries full");
        return ROSETTA_ERR_NOMEM;
    }

    tc_entry_t *entry = &tc->entries[tc->num_entries++];
    entry->guest_pc = guest_pc;
    entry->host_code = host_code;
    entry->host_code_size = code_size;
    entry->guest_insn_count = guest_insn_count;
    entry->exec_count = 0;

    return hash_table_put(&tc->lookup, guest_pc, entry);
}

void tcache_invalidate(tcache_t *tc, guest_addr_t start, size_t size)
{
    for (size_t i = 0; i < tc->num_entries; i++) {
        tc_entry_t *e = &tc->entries[i];
        if (e->guest_pc >= start && e->guest_pc < start + size) {
            hash_table_remove(&tc->lookup, e->guest_pc);
            e->host_code = NULL;
        }
    }
}

void tcache_flush_all(tcache_t *tc)
{
    hash_table_clear(&tc->lookup);
    tc->num_entries = 0;
    tc->code_used = 0;
    LOG_DEBUG("Translation cache flushed");
}

void tcache_dump_stats(const tcache_t *tc)
{
    printf("=== Translation Cache Stats ===\n");
    printf("Entries: %zu / %zu\n", tc->num_entries, tc->max_entries);
    printf("Code used: %zu / %zu bytes (%.1f%%)\n",
           tc->code_used, tc->code_buffer_size,
           100.0 * tc->code_used / tc->code_buffer_size);

    uint64_t total_exec = 0;
    for (size_t i = 0; i < tc->num_entries; i++)
        total_exec += tc->entries[i].exec_count;
    printf("Total block executions: %lu\n", total_exec);
}
