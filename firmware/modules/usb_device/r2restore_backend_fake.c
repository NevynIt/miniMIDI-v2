#include "device_backend.h"
#include "mm2_diag_fake.h"

#include <string.h>

enum { FAKE_QUEUED, FAKE_APPLIED, FAKE_CONFIGURED };

bool mm2_backend_init(mm2_device *d)
{
    d->fake.pullup = true;
    return true;
}

uint32_t mm2_backend_lock(void) { return 0; }
void mm2_backend_unlock(uint32_t key) { (void)key; }
uint64_t mm2_backend_now(mm2_device *d) { return d->fake.now; }

void mm2_fake_advance_us(mm2_device *d, uint64_t delta)
{
    if (UINT64_MAX - d->fake.now < delta) {
        d->fake.now = UINT64_MAX;
        mm2_fail_lifecycle(d, MM2_F_LIMIT);
    } else {
        d->fake.now += delta;
    }
}

static bool push_edge(mm2_device *d, uint8_t edge)
{
    struct mm2_fake_io *f = &d->fake;
    if (f->overflow || f->edge_len == MM2_FAKE_EDGES) {
        f->overflow = true;
        f->wire = false;
        return false;
    }
    f->edge[f->edge_len++] = edge;
    return true;
}

void mm2_fake_reset_queued(mm2_device *d) { (void)push_edge(d, FAKE_QUEUED); }

void mm2_fake_reset_processed(mm2_device *d)
{
    struct mm2_fake_io *f = &d->fake;
    if (!push_edge(d, FAKE_APPLIED)) return;
    /* Model effects at the scripted edge: bytes scripted after a later
       configure belong to new class FIFOs even if the owner pumps once. */
    f->rx_len = f->tx_len = 0;
    f->cdc_rx_len = f->cdc_tx_len = 0;
    f->wire = false;
}

void mm2_fake_configure(mm2_device *d)
{
    if (push_edge(d, FAKE_CONFIGURED)) d->fake.wire = d->fake.pullup;
}

void mm2_backend_pump(mm2_device *d)
{
    struct mm2_fake_io *f = &d->fake;
    if (f->overflow) {
        mm2_fail_lifecycle(d, MM2_F_LIMIT);
        return;
    }
    for (unsigned i = 0; i < f->edge_len; ++i) {
        switch (f->edge[i]) {
        case FAKE_QUEUED: mm2_edge_queued(d); break;
        case FAKE_APPLIED: mm2_edge_applied(d); break;
        case FAKE_CONFIGURED: mm2_edge_configured(d); break;
        default: mm2_fail_lifecycle(d, MM2_F_EDGE); break;
        }
    }
    f->edge_len = 0;
}

bool mm2_backend_pullup(mm2_device *d, bool connected)
{
    if (connected) {
        ++d->fake.set_calls;
        if (d->fake.fail_set) return false;
    }
    if (d->fake.pullup == connected) return false;
    d->fake.pullup = connected;
    d->fake.wire = false;
    return true; /* does not enqueue any reset or mount */
}

struct mm2_bus_sample mm2_backend_sample(mm2_device *d)
{
    const struct mm2_fake_io *const f = &d->fake;
    uint32_t flags = f->pullup ? f->post_flags : f->pre_flags;
    if (f->pullup && !f->false_readback) flags |= MM2_R_UP;
    if (f->pullup && !f->suppress_j) flags |= MM2_R_J;
    if (f->edge_len) flags |= MM2_R_QUEUE;
    return (struct mm2_bus_sample){.flags = flags};
}

bool mm2_backend_configured(mm2_device *d) { return d->fake.wire; }
bool mm2_backend_midi_pending(mm2_device *d) { return d->fake.rx_len != 0; }

static bool put_packet(uint8_t q[][4], uint8_t *len, const uint8_t p[4])
{
    if (*len == MM2_FAKE_PACKETS) return false;
    memcpy(q[*len], p, 4);
    ++*len;
    return true;
}

static bool take_packet(uint8_t q[][4], uint8_t *len, uint8_t p[4])
{
    if (!*len) return false;
    memcpy(p, q[0], 4);
    --*len;
    memmove(q, q + 1, (size_t)*len * 4);
    return true;
}

bool mm2_fake_put_midi(mm2_device *d, const uint8_t p[4])
{
    return d->fake.wire && put_packet(d->fake.rx, &d->fake.rx_len, p);
}

bool mm2_fake_take_midi(mm2_device *d, uint8_t p[4])
{
    return d->fake.wire && take_packet(d->fake.tx, &d->fake.tx_len, p);
}

bool mm2_backend_read_midi(mm2_device *d, uint8_t p[4])
{
    return take_packet(d->fake.rx, &d->fake.rx_len, p);
}

bool mm2_backend_send_midi(mm2_device *d, const uint8_t p[4])
{
    return put_packet(d->fake.tx, &d->fake.tx_len, p);
}

static size_t append(uint8_t *q, size_t cap, size_t *len, const uint8_t *p, size_t n)
{
    if (n > cap - *len) n = cap - *len;
    if (n) {
        memcpy(q + *len, p, n);
        *len += n;
    }
    return n;
}

static size_t consume(uint8_t *q, size_t *len, uint8_t *p, size_t n)
{
    if (n > *len) n = *len;
    if (n) {
        memcpy(p, q, n);
        *len -= n;
        if (*len) memmove(q, q + n, *len);
    }
    return n;
}

size_t mm2_fake_put_cdc(mm2_device *d, const uint8_t *p, size_t n)
{
    struct mm2_fake_io *f = &d->fake;
    return f->wire ? append(f->cdc_rx, sizeof(f->cdc_rx), &f->cdc_rx_len, p, n) : 0;
}

size_t mm2_fake_take_cdc(mm2_device *d, uint8_t *p, size_t n)
{
    struct mm2_fake_io *f = &d->fake;
    return f->wire ? consume(f->cdc_tx, &f->cdc_tx_len, p, n) : 0;
}

bool mm2_backend_read_cdc(mm2_device *d, uint8_t *p)
{
    return consume(d->fake.cdc_rx, &d->fake.cdc_rx_len, p, 1) == 1;
}

size_t mm2_backend_write_cdc(mm2_device *d, const uint8_t *p, size_t n)
{
    struct mm2_fake_io *f = &d->fake;
    /* Force retention of an immutable app suffix even before FIFO full. */
    if (n > 32) n = 32;
    return append(f->cdc_tx, sizeof(f->cdc_tx), &f->cdc_tx_len, p, n);
}
