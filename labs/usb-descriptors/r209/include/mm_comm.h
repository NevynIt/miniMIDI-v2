#ifndef MM_COMM_H
#define MM_COMM_H
#include "fw.h"
#if FW_VERSION != 1 || FW_FRAMES != 32
#error Requires R204 v1
#endif
#ifdef __cplusplus
extern "C" {
#endif
#define MC_VERSION 1u
#define MC_DEPTH 4u
#define MC_EVENTS 16u
#define MC_BYTES 64u
typedef enum { MC_OK, MC_EMPTY, MC_BUSY, MC_DOWN, MC_INVALID, MC_OVERFLOW, MC_ORDER } mc_result;
typedef enum { MC_RX, MC_TX } mc_direction;
/* Stable logical endpoint + cable identify the port. No per-event clock. */
typedef struct {
    uint8_t cable;
    fw_midi data;
} mc_event;
typedef struct {
    fw_clock clock;
    uint32_t count;
    mc_event event[MC_EVENTS];
} mc_window;
typedef struct {
    uint32_t size;
    uint8_t data[MC_BYTES];
} mc_frame;
typedef struct {
    uint32_t read, write;
} mc_cursor;
typedef struct {
    uint32_t id, generation;
} mc_session;
typedef struct {
    mc_cursor cursor;
    mc_window slot[MC_DEPTH];
    uint64_t next;
    uint32_t rate;
} mc_windows;
typedef struct {
    mc_cursor cursor;
    mc_frame slot[MC_DEPTH];
} mc_frames;
typedef struct {
    mc_session session;
    mc_windows midi[2];
    mc_frames bytes[2];
} mc_link;
/* Initialize link to zero. Owner only, with all producers/consumers quiesced.
   Nonzero id and unique nonzero generation on attach. {0,0} detaches. */
void mc_reset(mc_link*, mc_session);
/* Single producer + single consumer per direction/protocol. On refusal outputs
   and queues stay intact. Caller owns inputs and outputs, no alias to link. */
mc_result mc_put_midi(mc_link*, mc_session, mc_direction, const mc_window*);
mc_result mc_get_midi(mc_link*, mc_session, mc_direction, mc_window*);
mc_result mc_put_bytes(mc_link*, mc_session, mc_direction, const mc_frame*);
mc_result mc_get_bytes(mc_link*, mc_session, mc_direction, mc_frame*);
/* USB MIDI 1.0 short packets: channel messages and defined real-time bytes. */
typedef struct {
    uint8_t header, status, a, b;
} mc_packet;
mc_result mc_usb_rx(mc_link*, mc_session, fw_clock, const mc_packet*, uint32_t);
mc_result mc_usb_tx(mc_link*, mc_session, mc_packet*, uint32_t capacity, fw_clock*, uint32_t* count);
/* Optional CDC/UART line adapter. LF included. Reset at detach. Caller retries
   from input + used on BUSY. Never pass more than MC_BYTES per service step. */
typedef struct {
    mc_frame partial;
    uint32_t dropping;
    mc_session owner;
} mc_lines;
mc_result mc_feed(mc_link*, mc_session, mc_lines*, const uint8_t*, uint32_t, uint32_t* used);
#ifdef __cplusplus
}
#endif
#endif
