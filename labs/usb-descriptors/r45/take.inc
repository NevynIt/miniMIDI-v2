// Fixed memory. PCM is reduced to packet facts immediately inside YD C.
Meter meter;
struct Input {
    uint32_t us;
    Packet msg;
};
Input queued[32];
unsigned put, get, ignored, rxErrors, discarded, livePackets;
uint8_t input[32];
bool stream, dry, lit;
uint32_t start, elapsed, mode, which, why;

bool pollKeys() {
    uint32_t t = 0;
    int size = key_poll(apc, input, &t);
    if (size < 0 || size % 4) {
        ++rxErrors;
        return rxErrors < 4;
    }
    for (int i = 0; i < size; i += 4) {
        Packet m;
        memcpy(&m, input + i, 4);
        if (!m.keyEvent()) {
            ++ignored;
            continue;
        }
        ++livePackets;
        if (which != 'L') {
            ++discarded;
            continue;
        } // never mix replay with live
        if (put - get == 32) {
            ++rxErrors;
            continue;
        }
        queued[put++ % 32] = {t, m};
    }
    return true;
}

// Repaint the grid in groups of four every 2 ms. Two steady, opposite
// corners identify the loaded condition. No flashing or user input synthesis.
bool paint(unsigned first, bool on) {
    Packet packet[4];
    for (uint8_t j = 0; j < 4; j++) {
        uint8_t pad = first + j;
        packet[j] = {0x19, 0x96, pad, uint8_t(on && (pad == 0 || pad == 39) ? 5 : 0)};
    }
    if (on)
        lit = true;
    return bulk(1, packet, sizeof packet);
}
bool cleanup() {
    bool ok = true;
    if (stream) {
        if (alternate(0))
            stream = false;
        else
            ok = false;
    }
    if (dry) {
        bool restored = console(Restore);
        bool silent = console(Quiet);
        if (restored && silent)
            dry = false;
        else
            ok = false;
    }
    if (lit) {
        if (paint(0, false) && paint(36, false))
            lit = false;
        else
            ok = false;
    }
    return ok;
}

bool play(Input note) {
    if (meter.used >= Meter::limit)
        return false;
    auto msg = note.msg;
    auto submit = time_us_32();
    bool sent = bulk(5, &msg, 4);
    return meter.key(mode, note.msg, note.us, submit, time_us_32(), sent) && sent;
}
void take(char command) {
    if (!verified || !peers() || dry || stream || lit)
        return line("UNAVAILABLE");
    put = get = ignored = rxErrors = discarded = livePackets = 0;
    meter.phase[0] = meter.phase[1] = Counts{};
    for (auto& e : meter.ev)
        e = Event{};
    meter.used = meter.held = meter.pairs = meter.orphan = meter.duplicates = meter.quiet = meter.lastPCM =
        meter.gaps = 0;
    meter.prev = meter.pending = none;
    mode = command == 'B';
    which = command;
    why = 0;
    unsigned seconds = 0;
    if (command == 'L') {
        for (int i = 0; i < 3; ++i) {
            if (!uart_is_readable_within_us(uart0, 100000))
                return line("TIMEOUT");
            unsigned digit = uart_getc(uart0) - '0';
            if (digit > 9)
                return line("TIMEOUT");
            seconds = seconds * 10 + digit;
        }
        if (!seconds || seconds > 400)
            return line("TIMEOUT");
    }
    dry = true;
    if (!console(Dry)) {
        cleanup();
        return line("SETUP ERROR");
    }
    stream = true;
    if (!alternate(1)) {
        cleanup();
        return line("ALT ERROR");
    }
    line(command == 'L' ? "START LIVE" : mode ? "START BUSY" : "START IDLE");
    const bool live = command == 'L';
    const uint32_t duration = live ? seconds * 1000000u : 8500000;
    start = time_us_32();
    uint32_t stopAt = duration;
    unsigned redraw = 0, autoEvent = 0;
    audio_sof();
    while ((elapsed = time_us_32() - start) < stopAt) {
        watchdog_update();
        if (uart_is_readable(uart0)) {
            why = 1;
            break;
        }
        if (!peers()) {
            why = 2;
            break;
        }
        if ((io_bank0_hw->io[18].status | io_bank0_hw->io[19].status | io_bank0_hw->io[20].status) & 0x2000) {
            why = 3;
            break;
        }
        pump();
        int n = audio_sof();
        if (n < 0)
            continue;
        if (unsigned(n) == meter.prev) {
            ++meter.phase[mode].duplicates;
            continue;
        }
        uint32_t now = time_us_32();
        if (live && !mode && meter.pairs >= 4 && !meter.held) {
            mode = 1;
        }
        if (!pollKeys()) {
            why = 4;
            break;
        }
        meter.sof(mode, n);
        auto& stat = meter.phase[mode];
        if (!live && autoEvent < 16 &&
            elapsed >= 250000 + (autoEvent / 2) * 1000000 + (autoEvent % 2) * 120000) {
            auto p = phrase::event(autoEvent % 8);
            queued[put++ % 32] = {time_us_32(), {p.cin, p.status, p.key, p.value}};
            ++autoEvent;
        }
        // Leave headroom for C's single ISO transaction even on a burst.
        if (get < put && !play(queued[get++ % 32])) {
            why = 5;
            break;
        }
        while (time_us_32() - now < 220)
            tight_loop_contents();
        uint8_t pcm[196]{};
        int bytes = studio_in(studio, pcm, now + 800);
        uint32_t done = time_us_32();
        meter.pcm(mode, pcm, bytes, done);
        if (mode && (stat.sofs & 1)) {
            if (!paint(redraw * 4, true)) {
                why = 6;
                break;
            }
            redraw = (redraw + 1) % 10;
            ++stat.ledTx;
            stat.ledMessages += 4;
        }
        if (live && stat.sofs % 1000 == 0) {
            char tick[30];
            snprintf(tick, sizeof tick, "P %u %u %u", unsigned(mode), meter.pairs, meter.held);
            line(tick);
        }
    }
    meter.finish();
    bool ok = cleanup();
    char s[160];
    snprintf(s, sizeof s, "END %c %u %u %u %u %u %u %u %u %u %u %u %u %u", command, unsigned(why),
             unsigned(ok), unsigned(elapsed), meter.used, meter.pairs, meter.held, meter.orphan,
             meter.duplicates, livePackets, ignored, discarded, rxErrors, put - get);
    line(s);
}
