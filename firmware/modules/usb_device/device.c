#include "device_backend.h"

#include <string.h>

enum { MIDI_BUDGET = 4, CDC_RX_BUDGET = 64 };

static void bump(uint32_t *count)
{
    if (*count != UINT32_MAX) ++*count;
}

static mm1_handle music_handle(const mm1_device *d, uint16_t port)
{
    return (mm1_handle){{MM1_BASE, port}, d->generation};
}

bool mm1_device_init(mm1_device *d, mm1_device_links links)
{
    if (!d || !links.attach || !links.detach || !links.ingest || !links.read_route)
        return false;
    memset(d, 0, sizeof(*d));
    d->links = links;
    d->ready = mm1_backend_init(d);
    return d->ready;
}

void mm1_device_configured(mm1_device *d)
{
    if (d->configured) return;
    d->configured = true;
    if (d->generation == UINT32_MAX) {
        bump(&d->fault_count);
        return;
    }
    ++d->generation;
    mm1_handle tx = music_handle(d, MM1_MUSIC_TX);
    if (!d->links.attach(d->links.ctx, tx)) {
        bump(&d->fault_count);
        return;
    }
    if (!d->links.attach(d->links.ctx, music_handle(d, MM1_MUSIC_RX))) {
        bump(&d->fault_count);
        (void)d->links.detach(d->links.ctx, tx);
        return;
    }
    d->online = true;
}

void mm1_device_lost(mm1_device *d)
{
    const bool attached = d->online;
    d->online = false;
    d->configured = false;
    d->request_len = d->reply_pos = 0;
    d->discard_line = d->reply_pending = false;
    if (attached) {
        (void)d->links.detach(d->links.ctx, music_handle(d, MM1_MUSIC_TX));
        (void)d->links.detach(d->links.ctx, music_handle(d, MM1_MUSIC_RX));
    }
}

static bool valid_data(mm1_note n)
{
    return n.key <= 127 && n.velocity <= 127;
}

static bool decode(const uint8_t p[4], mm1_note *out)
{
    mm1_note n = {p[1], p[2], p[3]};
    const uint8_t kind = n.status >> 4;
    if ((kind != 8 && kind != 9) || p[0] != kind || !valid_data(n))
        return false;
    if (kind == 9 && n.velocity == 0) n.status ^= 0x10;
    *out = n;
    return true;
}

mm1_send mm1_device_send(mm1_device *d, mm1_handle dst, mm1_note n)
{
    const uint8_t kind = n.status >> 4;
    mm1_send result;
    if (!valid_data(n) || (kind != 8 && (kind != 9 || n.velocity == 0))) {
        result = MM1_INVALID;
    } else if (!d->online || dst.id.board != MM1_BASE ||
               dst.id.port != MM1_MUSIC_TX || dst.gen != d->generation) {
        result = MM1_OFFLINE;
    } else {
        const uint8_t packet[4] = {kind, n.status, n.key, n.velocity};
        result = mm1_backend_send_midi(d, packet);
    }
    bump(result == MM1_ACCEPTED ? &d->tx_count : &d->fault_count);
    return result;
}

static bool hex_digit(uint8_t c, uint32_t *value)
{
    if (c >= '0' && c <= '9') *value = (uint32_t)(c - '0');
    else if (c >= 'A' && c <= 'F') *value = (uint32_t)(c - 'A') + 10u;
    else return false;
    return true;
}

static uint8_t *write_group(uint8_t *out, uint32_t x)
{
    static const char digits[] = "0123456789ABCDEF";
    *out++ = ' ';
    for (unsigned shift = 32; shift != 0; ) {
        shift -= 4;
        *out++ = (uint8_t)digits[(x >> shift) & 15u];
    }
    return out;
}

static void snapshot(mm1_device *d, uint32_t tag)
{
    const mm1_state state = d->links.read_route(d->links.ctx);
    uint8_t *out = d->reply;
    *out++ = 'S';
    out = write_group(out, tag);
    out = write_group(out, d->generation);
    out = write_group(out, state.intent);
    out = write_group(out, state.rev);
    *out++ = ' ';
    *out++ = state.enabled ? '1' : '0';
    out = write_group(out, d->rx_count);
    out = write_group(out, d->tx_count);
    out = write_group(out, d->fault_count);
    *out = '\n';
    d->reply_pos = 0;
    d->reply_pending = true;
}

static bool parse_tag(const mm1_device *d, uint32_t *tag)
{
    if (d->discard_line || d->request_len != MM1_CDC_REQUEST_BYTES - 1 ||
        d->request[0] != 'Q' || d->request[1] != ' ') return false;
    *tag = 0;
    for (unsigned i = 2; i < MM1_CDC_REQUEST_BYTES - 1; ++i) {
        uint32_t digit;
        if (!hex_digit(d->request[i], &digit)) return false;
        *tag = (*tag << 4) | digit;
    }
    return true;
}

static void flush_reply(mm1_device *d)
{
    const size_t n = mm1_backend_write_cdc(d, d->reply + d->reply_pos,
                                          MM1_CDC_REPLY_BYTES - d->reply_pos);
    d->reply_pos = (uint8_t)(d->reply_pos + n);
    if (d->reply_pos == MM1_CDC_REPLY_BYTES) d->reply_pending = false;
}

static void service_cdc(mm1_device *d)
{
    if (d->reply_pending) {
        flush_reply(d);
        return;
    }
    for (unsigned i = 0; i < CDC_RX_BUDGET; ++i) {
        uint8_t byte;
        if (!mm1_backend_read_cdc(d, &byte)) break;
        if (byte == '\n') {
            uint32_t tag;
            const bool ok = parse_tag(d, &tag);
            d->request_len = 0;
            d->discard_line = false;
            if (ok) {
                snapshot(d, tag);
                flush_reply(d);
                break;
            }
        } else if (d->request_len == MM1_CDC_REQUEST_BYTES - 1) {
            d->discard_line = true;
        } else {
            d->request[d->request_len++] = byte;
        }
    }
}

void mm1_device_service(mm1_device *d)
{
    if (!d->ready) return;
    mm1_backend_pump(d);
    if (!d->online) return;
    for (unsigned i = 0; i < MIDI_BUDGET; ++i) {
        uint8_t packet[4];
        uint64_t at_us;
        if (!mm1_backend_read_midi(d, packet, &at_us)) break;
        mm1_note note;
        if (!decode(packet, &note)) {
            bump(&d->fault_count);
            continue;
        }
        bump(&d->rx_count);
        const mm1_event e = {music_handle(d, MM1_MUSIC_RX), at_us, note};
        const mm1_flow result = d->links.ingest(d->links.ctx, e);
        if (result != MM1_OK && result != MM1_IGNORED) bump(&d->fault_count);
    }
    service_cdc(d);
}
