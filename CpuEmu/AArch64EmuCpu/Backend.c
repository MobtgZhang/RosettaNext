#include "Aarch64Emu/Backend.h"
#include "Aarch64Emu/Log.h"
#include <string.h>

void code_buffer_init(code_buffer_t *cb, uint8_t *data, size_t capacity)
{
    cb->data = data;
    cb->capacity = capacity;
    cb->offset = 0;
}

void code_buffer_emit8(code_buffer_t *cb, uint8_t val)
{
    if (cb->offset < cb->capacity)
        cb->data[cb->offset++] = val;
}

void code_buffer_emit16(code_buffer_t *cb, uint16_t val)
{
    code_buffer_emit8(cb, (uint8_t)(val & 0xFF));
    code_buffer_emit8(cb, (uint8_t)(val >> 8));
}

void code_buffer_emit32(code_buffer_t *cb, uint32_t val)
{
    code_buffer_emit8(cb, (uint8_t)(val & 0xFF));
    code_buffer_emit8(cb, (uint8_t)((val >> 8) & 0xFF));
    code_buffer_emit8(cb, (uint8_t)((val >> 16) & 0xFF));
    code_buffer_emit8(cb, (uint8_t)(val >> 24));
}

void code_buffer_emit64(code_buffer_t *cb, uint64_t val)
{
    code_buffer_emit32(cb, (uint32_t)(val & 0xFFFFFFFF));
    code_buffer_emit32(cb, (uint32_t)(val >> 32));
}

void code_buffer_emit_bytes(code_buffer_t *cb, const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0; i < len; i++)
        code_buffer_emit8(cb, p[i]);
}

size_t code_buffer_size(const code_buffer_t *cb)
{
    return cb->offset;
}

rosetta_status_t backend_create(backend_t *be)
{
    memset(be, 0, sizeof(*be));

#if defined(ROSETTA_HOST_X86_64)
    be->ops = &backend_x86_64_ops;
#elif defined(ROSETTA_HOST_AARCH64)
    be->ops = &backend_aarch64_ops;
#elif defined(ROSETTA_HOST_LOONG64)
    be->ops = &backend_loong64_ops;
#elif defined(ROSETTA_HOST_RISCV64)
    be->ops = &backend_riscv64_ops;
#else
    LOG_FATAL("No backend available for this architecture");
    return ROSETTA_ERR_UNIMPL;
#endif

    LOG_INFO("Backend: %s (%s)", be->ops->name, "initialized");
    return be->ops->init ? be->ops->init(be->ctx) : ROSETTA_OK;
}

void backend_destroy(backend_t *be)
{
    if (be->ops && be->ops->destroy)
        be->ops->destroy(be->ctx);
}

rosetta_status_t backend_compile(backend_t *be, const ir_block_t *blk,
                                 code_buffer_t *cb, void *helper_fn)
{
    if (!be->ops || !be->ops->compile)
        return ROSETTA_ERR_UNIMPL;

    rosetta_status_t st;

    if (be->ops->emit_prologue) {
        st = be->ops->emit_prologue(be->ctx, cb);
        if (st != ROSETTA_OK) return st;
    }

    st = be->ops->compile(be->ctx, blk, cb, helper_fn);
    if (st != ROSETTA_OK) return st;

    if (be->ops->emit_epilogue) {
        st = be->ops->emit_epilogue(be->ctx, cb);
        if (st != ROSETTA_OK) return st;
    }

    return ROSETTA_OK;
}
