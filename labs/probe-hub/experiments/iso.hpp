// The only audio device eligible here is the unused UAC1 adapter.
// OUT carries only digital silence. Observe IN packet lengths and discard data.
extern "C" int audio_sof();
extern "C" int audio_iso(uint8_t, uint8_t, uint8_t *, unsigned, uint32_t);
static bool alt(int a, int itf, int setting) {
    xfer_result_t result = XFER_RESULT_FAILED;
    return tuh_interface_set(a, itf, setting, nullptr, uintptr_t(&result)) && result == XFER_RESULT_SUCCESS;
}
static void trial(uint mode, uint duration) {
    int a = 0;
    for (int i = 1; i < N; ++i) {
        auto &t = tree[i];
        if (t.vid == 0x001f && t.pid == 0x0b21 && t.len == 218 && tuh_mounted(i)) {
            if (a)
                return reply("ISO ambiguous");
            a = i;
        }
    }
    if (!a || duration < 100 || duration > 20000 || mode < 1 || mode > 3 || sending || current >= 0)
        return reply("ISO unavailable");
    static uint8_t silence[192] = {}, sink[208];
    bool out = mode & 1, in = mode & 2;
    bool playback = out && alt(a, 1, 1);
    bool capture = in && alt(a, 2, 1);
    uint sent = 0, received = 0, bad = 0, failed = 0, miss = 0, frames = 0, peak = 0, bytes = 0, low = 999,
         high = 0;
    // Give the ADC 20 ms after changing alternate settings. Discard a pending
    // SOF from before the measurement. Count duplicate reads separately.
    uint warm = time_us_32();
    while (time_us_32() - warm < 20000) {
        tdm::service();
        tuh_task_ext(0, false);
    }
    audio_sof();
    uint start = time_us_32(), dupes = 0, first_error = 0, late = 0;
    int prev = -1;
    if (playback || capture)
        while (time_us_32() - start < duration * 1000u) {
            tdm::service();
            tuh_task_ext(0, false);
            if (!tuh_mounted(a))
                break;
            int n = audio_sof();
            if (n < 0)
                continue;
            if (prev == n) {
                dupes++;
                continue;
            }
            if (prev >= 0)
                miss += (n - prev - 1) & 2047;
            prev = n;
            ++frames;
            uint now = time_us_32(), deadline = now + 800;
            if (playback) {
                int r = audio_iso(a, 3, silence, sizeof silence, deadline);
                if (r == 192)
                    ++sent;
                else
                    ++failed;
            }
            if (capture) {
                while (time_us_32() - now < 220)
                    tdm::service();
                int r = audio_iso(a, 0x83, sink, sizeof sink, deadline);
                if (r > 0) {
                    ++received;
                    bytes += r;
                    if (uint(r) < low)
                        low = r;
                    if (uint(r) > high)
                        high = r;
                    if (r < 94 || r > 98 || (r & 1))
                        ++bad;
                } else
                    ++failed;
            }
            if (failed && !first_error)
                first_error = frames;
            uint used = time_us_32() - now;
            if (used > 800)
                ++late;
            if (used > peak)
                peak = used;
        }
    uint elapsed = time_us_32() - start;
    bool closed = (!capture || alt(a, 2, 0));
    if (playback)
        closed = alt(a, 1, 0) && closed;
    memset(sink, 0, sizeof sink);
    reply("ISO mode=%u alt=%u/%u us=%u sof=%u missing=%u out=%u in=%u bytes=%u min=%u max=%u skew=%u "
          "failed=%u peak_us=%u closed=%u repeated=%u first_error=%u late=%u",
          mode, playback, capture, elapsed, frames, miss, sent, received, bytes, low, high, bad, failed, peak,
          closed, dupes, first_error, late);
}
