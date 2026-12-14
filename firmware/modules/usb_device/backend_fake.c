#include "device_backend.h"
#include "slice1_fake.h"

#include <string.h>

bool mm1_backend_init(mm1_device *d)
{
    (void)d;
    return true;
}

static void clear_io(struct mm1_device_fake_storage *f)
{
    f->rx_len = f->tx_len = f->cdc_rx_len = f->cdc_tx_len = 0;
}

static void schedule(mm1_device *d, bool configured)
{
    struct mm1_device_fake_storage *f = &d->fake;
    if (f->failed || configured == f->configured) return;
    if (f->edge_len == MM1_FAKE_EDGE_CAP) {
        f->configured = false;
        f->failed = true;
        f->edge_len = 0;
        clear_io(f);
        return;
    }
    f->configured = configured;
    f->edges[f->edge_len++] = configured;
    if (!configured) clear_io(f);
}

void mm1_fake_configure(mm1_device *d) { schedule(d, true); }
void mm1_fake_loss(mm1_device *d) { schedule(d, false); }
void mm1_fake_tx_block(mm1_device *d, bool blocked) { d->fake.blocked = blocked; }

void mm1_backend_pump(mm1_device *d)
{
    struct mm1_device_fake_storage *f = &d->fake;
    if (f->failed) {
        mm1_device_lost(d);
        return;
    }
    for (uint8_t i = 0; i < f->edge_len; ++i) {
        if (f->edges[i]) mm1_device_configured(d);
        else mm1_device_lost(d);
    }
    f->edge_len = 0;
}

static bool put_packet(uint8_t q[][4], uint8_t *len, const uint8_t packet[4])
{
    if (*len == MM1_FAKE_MIDI_CAP) return false;
    memcpy(q[*len], packet, 4);
    ++*len;
    return true;
}

static bool take_packet(uint8_t q[][4], uint8_t *len, uint8_t packet[4])
{
    if (!*len) return false;
    memcpy(packet, q[0], 4);
    --*len;
    memmove(q, q + 1, (size_t)*len * 4);
    return true;
}

bool mm1_fake_put_midi(mm1_device *d, const uint8_t packet[4])
{
    return d->fake.configured && put_packet(d->fake.rx, &d->fake.rx_len, packet);
}

bool mm1_fake_take_midi(mm1_device *d, uint8_t packet[4])
{
    return take_packet(d->fake.tx, &d->fake.tx_len, packet);
}

bool mm1_backend_read_midi(mm1_device *d, uint8_t packet[4], uint64_t *at_us)
{
    if (!take_packet(d->fake.rx, &d->fake.rx_len, packet)) return false;
    *at_us = ++d->fake.clock_us;
    return true;
}

mm1_send mm1_backend_send_midi(mm1_device *d, const uint8_t packet[4])
{
    struct mm1_device_fake_storage *f = &d->fake;
    if (!f->configured || f->edge_len) return MM1_OFFLINE;
    return !f->blocked && put_packet(f->tx, &f->tx_len, packet)
           ? MM1_ACCEPTED : MM1_FULL;
}

static size_t append(uint8_t *q, uint8_t *len, const uint8_t *p, size_t count)
{
    const size_t room = MM1_FAKE_CDC_CAP - *len;
    if (count > room) count = room;
    if (count) memcpy(q + *len, p, count);
    *len = (uint8_t)(*len + count);
    return count;
}

static size_t consume(uint8_t *q, uint8_t *len, uint8_t *p, size_t count)
{
    if (count > *len) count = *len;
    if (count) memcpy(p, q, count);
    *len = (uint8_t)(*len - count);
    memmove(q, q + count, *len);
    return count;
}

size_t mm1_fake_put_cdc(mm1_device *d, const uint8_t *bytes, size_t count)
{
    struct mm1_device_fake_storage *f = &d->fake;
    return f->configured ? append(f->cdc_rx, &f->cdc_rx_len, bytes, count) : 0;
}

size_t mm1_fake_take_cdc(mm1_device *d, uint8_t *out, size_t count)
{
    return consume(d->fake.cdc_tx, &d->fake.cdc_tx_len, out, count);
}

bool mm1_backend_read_cdc(mm1_device *d, uint8_t *byte)
{
    return consume(d->fake.cdc_rx, &d->fake.cdc_rx_len, byte, 1) != 0;
}

size_t mm1_backend_write_cdc(mm1_device *d, const uint8_t *p, size_t count)
{
    struct mm1_device_fake_storage *f = &d->fake;
    if (!f->configured || f->edge_len) return 0;
    /* Model a status line split across full-speed packets. */
    if (count > 64) count = 64;
    return append(f->cdc_tx, &f->cdc_tx_len, p, count);
}
