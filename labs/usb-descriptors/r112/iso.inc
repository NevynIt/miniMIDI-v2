// One pre-authorized R9 full-speed UAC1 card. The ordinary endpoint pool
// remains 64-byte bulk/interrupt. ISO DATA0 needs no ACK or retry.
#include "iso.h"
#ifdef R112_BIT_LOOP
#define encode_audio pio_usb_ll_encode_tx_data
#else
#include "nrzi.h"
#endif
#include "hardware/dma.h"
volatile Iso iso;
static AudioPacket silence, marker[2], audio[ringSize];
static void encode(AudioPacket* p, const int16_t* s) {
    uint8_t wire[196] = {USB_SYNC, USB_PID_DATA0};
    memcpy(wire + 2, s, 192);
    p->crc = calc_usb_crc16(wire + 2, 192);
    wire[194] = p->crc;
    wire[195] = p->crc >> 8;
    p->size = encode_audio(wire, sizeof wire, p->bytes);
    p->left = p->right = 0;
    for (unsigned i = 0; i < 96; i += 2) {
        p->left += s[i] != 0;
        p->right += s[i + 1] != 0;
    }
}
void init_packets(void) {
#ifndef R112_BIT_LOOP
    init_nrzi();
#endif
    int16_t s[96] = {0};
    encode(&silence, s);
    for (unsigned ch = 0; ch < 2; ch++) {
        memset(s, 0, sizeof s);
        // Bipolar, zero mean, -60 dBFS peak. One 1 kHz cycle.
        for (unsigned i = 0; i < 48; i++)
            s[2 * i + ch] = (i < 24 ? 32 : -32);
        encode(&marker[ch], s);
    }
}
void publish(unsigned index, const int16_t* samples) {
    AudioPacket* p = &audio[index % ringSize];
    encode(p, samples);
    p->tag = index;
    __atomic_store_n(&iso.produced, index + 1, __ATOMIC_RELEASE);
}
static inline void r112_sof(pio_port_t* pp, unsigned frame) {
    if (!iso.mode)
        return;
    unsigned now = time_us_32();
    if ((int32_t)(now - iso.lease) >= 0 || iso.frames >= iso.limit) {
        iso.mode = 0;
        iso.expired = 1;
        return;
    }
    if (!iso.frames) {
        iso.t0 = now;
        iso.firstSof = frame;
    } else {
        unsigned gap = now - iso.last;
        if (gap < iso.minGap)
            iso.minGap = gap;
        if (gap > iso.maxGap)
            iso.maxGap = gap;
        if (gap >= 1500 || frame != iso.lastSof + 1)
            iso.misses++;
    }
    iso.last = now;
    iso.lastSof = frame;
    unsigned n = iso.frames++;
    if (iso.mode & 1) {
        AudioPacket* p = &silence;
        unsigned take = 0;
        if (iso.start && !iso.muted && n >= iso.wait) {
            unsigned k = n - iso.wait;
            if (iso.start == 1) {
                if (k < 50)
                    p = &marker[0];
                if (k >= 100 && k < 150)
                    p = &marker[1];
            } else if (k < blocks) {
                unsigned read = iso.consumed;
                unsigned count = __atomic_load_n(&iso.produced, __ATOMIC_ACQUIRE) - read;
                if (!k)
                    iso.depth = count;
                if (count < iso.minDepth)
                    iso.minDepth = count;
                if (!count || audio[read % ringSize].tag != read) {
                    iso.underruns++;
                    iso.muted = 1;
                } else {
                    p = &audio[read % ringSize];
                    take = 1;
                }
            }
        }
        park_receiver(pp);
        pio_usb_bus_send_token(pp, USB_PID_OUT, iso.addr, 3);
        pio_usb_bus_usb_transfer(pp, p->bytes, p->size);
        if (dma_hw->ch[pp->tx_ch].ctrl_trig & DMA_CH0_CTRL_TRIG_AHB_ERROR_BITS)
            iso.dmaError++;
        iso.tx++;
        if (p == &silence)
            iso.z++;
        else {
            iso.left += p->left;
            iso.right += p->right;
            iso.hash = (iso.hash ^ p->crc) * 16777619u;
        }
        if (take) {
            iso.music++;
            __atomic_store_n(&iso.consumed, iso.consumed + 1, __ATOMIC_RELEASE);
        }
    }
    if (iso.mode & 2) {
        park_receiver(pp);
        pio_usb_bus_send_token(pp, USB_PID_IN, iso.addr, 3);
        int len = pio_usb_bus_receive_packet_and_handshake(pp, 0);
        pio_sm_set_enabled(pp->pio_usb_rx, pp->sm_rx, false);
        if (len >= 0 && len <= 208 && !(len & 1) && pp->usb_rx_buffer[0] == USB_SYNC &&
            pp->usb_rx_buffer[1] == USB_PID_DATA0) {
            iso.rx++;
            iso.bytes += len;
            if (!len) {
                iso.blank++;
                iso.lastBlank = n + 1;
            }
            if (len && len < 96)
                iso.shortRx++;
            if (len > 96)
                iso.longRx++;
            if (len && (unsigned)len < iso.payloadMin)
                iso.payloadMin = len;
            if ((unsigned)len > iso.maxRx)
                iso.maxRx = len;
            if ((unsigned)len < iso.minRx)
                iso.minRx = len;
        } else {
            if (!iso.bad)
                iso.firstBad = n + 1;
            iso.bad++;
        }
        // Only aggregates may leave the IRQ.
        memset(pp->usb_rx_buffer, 0, sizeof pp->usb_rx_buffer);
    }
    unsigned cost = time_us_32() - now;
    if (cost > iso.maxCost)
        iso.maxCost = cost;
}
