#include "audio.h"
#if MM_MEMORY_VERSION != 1 || FRAME_CLOCK_VERSION != 1
#error "requires memory and clock v1"
#endif
bool audio_bind(audio_lane *l, mm_track *t, unsigned lead) {
    if (!l || !t || lead > 31 || lead > t->future)
        return false;
    *l = (audio_lane){.track = t, .lead = lead};
    return true;
}
bool audio_begin(audio_lane *l, const frame_tick *tick) {
    if (!l || !l->track || !tick || tick->block.frames != FW_FRAMES || !tick->block.rate ||
        tick->block.first % FW_FRAMES)
        return false;
    uint64_t b = tick->block.first / FW_FRAMES;
    if (l->started && (l->epoch != tick->epoch || l->rate != tick->block.rate || b <= l->now))
        return false;
    if (!mm_advance(l->track, b))
        return false;
    uint64_t delta = b - l->now;
    l->ready = delta >= 32 ? 0 : l->ready >> delta;
    if (!l->started) {
        l->first = b;
        l->rate = tick->block.rate;
        l->epoch = tick->epoch;
        l->started = true;
    }
    l->now = b;
    l->taken = false;
    return true;
}
audio_result audio_put(audio_lane *l, const int16_t *in) {
    if (!l || !in || !l->started || (!l->lead && l->taken))
        return AUDIO_INVALID;
    uint32_t bit = 1u << l->lead;
    if (l->ready & bit)
        return AUDIO_INVALID;
    mm_write w = {0};
    if (!mm_writer(l->track, &w))
        return AUDIO_BUSY;
    int16_t *p = mm_output(&w, l->lead);
    for (unsigned i = 0; i < FW_FRAMES; i++)
        p[i] = in[i];
    mm_publish(&w);
    l->ready |= bit;
    return AUDIO_OK;
}
audio_result audio_get(audio_lane *l, int16_t *out) {
    if (!l || !out || !l->started || l->taken)
        return AUDIO_INVALID;
    l->taken = true;
    audio_result status = l->now - l->first < l->lead ? AUDIO_PRIME : AUDIO_MISS;
    if (l->ready & 1) {
        mm_read r = {0};
        if (mm_reader(l->track, &r)) {
            const int16_t *p = mm_input(&r, 0);
            for (unsigned i = 0; i < FW_FRAMES; i++)
                out[i] = p[i];
            mm_release(&r);
            return AUDIO_OK;
        }
        status = AUDIO_BUSY;
    }
    for (unsigned i = 0; i < FW_FRAMES; i++)
        out[i] = 0;
    return status;
}
bool audio_pull(audio_pair *pair, int16_t *out, audio_result result[2]) {
    if (!pair || !out || !result)
        return false;
    audio_lane *a = &pair->left, *b = &pair->right;
    if (!a->started || !b->started || a->taken || b->taken || a->track == b->track || a->epoch != b->epoch ||
        a->rate != b->rate || a->now != b->now)
        return false;
    int16_t temp[FW_FRAMES];
    for (unsigned c = 0; c < 2; c++) {
        result[c] = audio_get(c ? b : a, temp);
        for (unsigned i = 0; i < FW_FRAMES; i++)
            out[2 * i + c] = temp[i];
    }
    return true;
}
