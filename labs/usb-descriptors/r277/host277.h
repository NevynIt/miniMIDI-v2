#ifndef HOST277_H
#define HOST277_H
#include "mm_comm.h"
#include "audio.h"
typedef struct {
    uint32_t hub, msc1, audio2, midi3; // VID <<16 | PID, physical port order
    unsigned cables_in, cables_out;
    bool role, cc, vbus, topology;
} rack277;
typedef enum { IDLE277, READ277, HALTED277 } bulk277;
typedef struct {
    mc_link link;
    uint32_t epoch;
    uint64_t ticket, started;
    bulk277 bulk;
} host277;
// Zero initialize. Single owner. Quiesce before detach, release downstream notes.
bool mount277(host277*, rack277);
void detach277(host277*);
mc_result receive277(host277*, uint32_t epoch, fw_clock, const mc_packet*, unsigned);
bool pull277(host277*, uint32_t epoch, audio_pair*, int16_t lr[64], audio_result status[2]);
uint64_t read277(host277*, uint64_t us); // nonzero ticket authorizes one read-only 2 KiB request
bool finish277(host277*, uint64_t ticket, uint64_t us, unsigned bytes, bool stalled);
bool poll277(host277*, uint64_t us);          // true if newly timed out
bool recovered277(host277*, uint64_t ticket); // only after transport drained and cleared
#endif
