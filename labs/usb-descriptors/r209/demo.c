#include "mm_comm.h"
// Test double. Single-threaded snapshots are taken between actions.
static mc_link link;
static mc_session session;
static mc_lines lines;
static unsigned generation, rx, tx;
static uint32_t row[10];
static const mc_packet inbound[] = {{9, 144, 62, 81}, {0x19, 144, 62, 70}, {8, 128, 62, 0}};
static const mc_frame response = {3, {'O', 'K', 10}};
static const uint8_t part[] = {'i', 'd'}, end[] = {10};
static unsigned depth(const mc_cursor* q) {
    return q->write - q->read;
}
unsigned field(unsigned i) {
    return i < 10 ? row[i] : 0;
}
unsigned step(unsigned action) {
    mc_window w;
    mc_frame frame;
    mc_packet packet[1];
    fw_clock clock;
    uint32_t n = 0;
    mc_result r = MC_OK;
    row[6] = row[7] = row[8] = row[9] = 0;
    switch (action) {
    case 0:
        session.id = 7;
        session.generation = ++generation;
        mc_reset(&link, session);
        rx = tx = 0;
        lines.partial.size = lines.dropping = 0;
        break;
    case 1:
        r = mc_usb_rx(&link, session, (fw_clock){rx, 48000, 32}, inbound, 3);
        if (r == MC_OK) {
            row[6] = rx;
            rx += 32;
        }
        break;
    case 2:
        r = mc_get_midi(&link, session, MC_RX, &w);
        if (r == MC_OK) {
            row[6] = w.clock.first;
            for (unsigned i = 0; i < w.count; i++) {
                mc_event e = w.event[i];
                row[7 + i] =
                    ((unsigned)e.cable << 24) | ((unsigned)e.data.status << 16) | (e.data.a << 8) | e.data.b;
            }
        }
        break;
    case 3:
        w.clock.first = tx;
        w.clock.frames = 32;
        w.clock.rate = 48000;
        w.count = 1;
        w.event[0] = (mc_event){1, {0x90, 36, 110}};
        r = mc_put_midi(&link, session, MC_TX, &w);
        if (r == MC_OK) {
            row[6] = tx;
            tx += 32;
        }
        break;
    case 4:
        r = mc_usb_tx(&link, session, packet, 1, &clock, &n);
        if (r == MC_OK) {
            row[6] = clock.first;
            row[7] = ((unsigned)packet->header << 24) | (packet->status << 16) | (packet->a << 8) | packet->b;
        }
        break;
    case 5:
    case 6:
        r = mc_feed(&link, session, &lines, action == 5 ? part : end, action == 5 ? 2 : 1, &n);
        row[6] = n;
        break;
    case 7:
    case 9:
        r = mc_get_bytes(&link, session, action == 7 ? MC_RX : MC_TX, &frame);
        if (r == MC_OK) {
            row[6] = frame.size;
            for (unsigned i = 0; i < frame.size && i < 3; i++)
                row[7 + i] = frame.data[i];
        }
        break;
    case 8:
        r = mc_put_bytes(&link, session, MC_TX, &response);
        break;
    case 10:
        mc_reset(&link, (mc_session){0, 0});
        lines.partial.size = lines.dropping = 0;
        break;
    default:
        r = MC_INVALID;
    }
    row[0] = link.session.generation;
    for (unsigned i = 0; i < 2; i++) {
        row[1 + i] = depth(&link.midi[i].cursor);
        row[3 + i] = depth(&link.bytes[i].cursor);
    }
    row[5] = lines.partial.size;
    return r;
}
#ifdef NATIVE
#include <stdio.h>
int main(void) {
    int n;
    while (scanf("%d", &n) == 1) {
        unsigned result = step(n);
        printf("%d,%u", n, result);
        for (unsigned i = 0; i < 10; i++)
            printf(",%u", field(i));
        puts("");
    }
}
#endif
