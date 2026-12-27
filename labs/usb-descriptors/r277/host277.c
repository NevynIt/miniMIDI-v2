#include "host277.h"
#define LIMIT_US 40000u
void detach277(host277* h) {
    mc_reset(&h->link, (mc_session){0});
    h->bulk = IDLE277;
}
bool mount277(host277* h, rack277 r) {
    if (h->link.session.id || h->epoch == UINT32_MAX || !r.role || !r.cc || !r.vbus || !r.topology ||
        r.hub != 0x21092822 || r.msc1 != 0x8644800b || r.audio2 != 0x001f0b21 || r.midi3 != 0xf00d0096 ||
        r.cables_in != 2 || r.cables_out != 2)
        return false;
    mc_reset(&h->link, (mc_session){3, ++h->epoch});
    return true;
}
mc_result receive277(host277* h, uint32_t epoch, fw_clock clk, const mc_packet* p, unsigned n) {
    if (!h->link.session.id || epoch != h->epoch)
        return MC_DOWN;
    if (n > MC_EVENTS || (n && !p))
        return MC_INVALID;
    for (unsigned i = 0; i < n; ++i)
        if (p[i].header >= 32)
            return MC_INVALID;
    return mc_usb_rx(&h->link, h->link.session, clk, p, n);
}
bool pull277(host277* h, uint32_t epoch, audio_pair* p, int16_t lr[64], audio_result status[2]) {
    return h->link.session.id && epoch == h->epoch && audio_pull(p, lr, status);
}
uint64_t read277(host277* h, uint64_t us) {
    if (!h->link.session.id || h->bulk != IDLE277 || h->ticket == UINT64_MAX)
        return 0;
    h->started = us;
    h->bulk = READ277;
    return ++h->ticket;
}
bool poll277(host277* h, uint64_t us) {
    if (h->bulk != READ277 || us < h->started || us - h->started < LIMIT_US)
        return false;
    h->bulk = HALTED277;
    return true;
}
bool finish277(host277* h, uint64_t ticket, uint64_t us, unsigned bytes, bool stalled) {
    if (h->bulk != READ277 || ticket != h->ticket || us < h->started || poll277(h, us))
        return false;
    h->bulk = stalled || bytes != 2048 ? HALTED277 : IDLE277;
    return h->bulk == IDLE277;
}
bool recovered277(host277* h, uint64_t ticket) {
    if (h->bulk != HALTED277 || h->ticket != ticket)
        return false;
    h->bulk = IDLE277;
    return true;
}
