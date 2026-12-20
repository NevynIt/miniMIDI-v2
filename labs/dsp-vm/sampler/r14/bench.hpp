// Included inside trial after the read-only R12 verifier and extent reader.
// Playback is a 48 kHz timer and a running digital checksum. No physical sink.
struct Report {
    unsigned blocks, firstPCM, firstBlock, start, latest, cost, late, firstLate;
    unsigned firstGap, pages, longest, bytes, quietPages, firstWrap, voicesWrapped;
    unsigned digest, regions;
};
static Report out;
static unsigned goal, keys;
static palette::Piece piece;
static unsigned regionHits[4];
static uint64_t origin, deadline;
static volatile bool playing;
static bool armed;

// Count an underrun even if just the neighbour of an interpolated sample was
// absent.
static void render() {
    unsigned pos[MaxVoices];
    for (unsigned j = 0; j < MaxVoices; ++j)
        pos[j] = player.voices[j].pos;
    player.tick();
    for (unsigned j = 0; j < MaxVoices; ++j) {
        auto &v = player.voices[j];
        if (!v.z)
            continue;
        if (v.pos < pos[j] && v.looping()) {
            if (!out.firstWrap)
                out.firstWrap = out.blocks + 1;
            out.voicesWrapped |= 1u << j;
        }
        unsigned z = v.z - player.index.zones;
        unsigned bit = 1u << (z % 32);
        if (!(regionHits[z / 32] & bit)) {
            ++out.regions;
            regionHits[z / 32] |= bit;
        }
    }
    if (!out.firstGap && player.stats.starved)
        out.firstGap = out.blocks + 1;
    if (!out.firstBlock) {
        for (unsigned j = 0; j < Block; ++j)
            if (player.left[j] || player.right[j]) {
                out.firstBlock = out.blocks + 1;
                out.firstPCM = time_us_32() - out.start;
                break;
            }
    }
    out.digest = update(out.digest, reinterpret_cast<uint8_t *>(player.left), 2 * Block);
    out.digest = update(out.digest, reinterpret_cast<uint8_t *>(player.right), 2 * Block);
    ++out.blocks;
}

static void playBlock(unsigned alarm) {
    unsigned t = time_us_32();
    if (!playing)
        return;
    if (!out.blocks)
        out.start = t;
    palette::event(player, piece, keys, out.blocks);
    render();
    unsigned end = time_us_32();
    out.latest = std::max(out.latest, t - unsigned(deadline));
    out.cost = std::max(out.cost, end - t);
    deadline = origin + out.blocks * 4000u / 3;
    if (int(end - unsigned(deadline)) > 0) {
        if (!out.late++)
            out.firstLate = out.blocks;
        // Count a failure and let the foreground service the card after a miss.
        auto slip = end - unsigned(deadline) + 64;
        origin += slip;
        deadline += slip;
    }
    if (out.blocks == goal) {
        playing = false;
        return;
    }
    if (hardware_alarm_set_target(alarm, from_us_since_boot(deadline)))
        hardware_alarm_force_irq(alarm);
}
static bool service(bool raw) {
    auto irq = save_and_disable_interrupts();
    bool need = player.request();
    restore_interrupts(irq);
    if (!need) {
        busy_wait_us_32(24);
        return true;
    }
    unsigned t = time_us_32();
    auto q = player.cache.request;
    if (!fetch(q, bytes, raw))
        return false;
    unsigned elapsed = time_us_32() - t;
    out.longest = std::max(out.longest, elapsed);
    out.pages++;
    out.bytes += q.size;
    irq = save_and_disable_interrupts();
    if (out.blocks >= goal / 2)
        ++out.quietPages;
    bool ok = player.cache.supply(bytes, q.size);
    restore_interrupts(irq);
    return ok;
}

// Cross-check file-relative reads against a separate FatFs seek path, including
// unaligned ends and a short final range. This path is never in the timer.
static bool compare() {
    if (!sameCard())
        return false;
    unsigned count = 0;
    for (unsigned i = 0; i < player.index.head->zones; ++i) {
        const auto &z = player.index.zones[i];
        unsigned len = z.frames * z.stride();
        for (unsigned pos : {0u, (i * 2654435761u) % len, len - std::min(len, 1537u)}) {
            Request q{z.file, z.offset + pos, std::min(len - pos, PageBytes)};
            if (!fetch(q, bytes, true))
                return false;
            uint8_t other[PageBytes];
            if (!fetch(q, other, false) || memcmp(bytes, other, q.size))
                return false;
            ++count;
        }
    }
    closeAll();
    print("matched ranges=%u\n", count);
    return true;
}

static bool arm(unsigned rolling, unsigned share, unsigned wet, unsigned split) {
    armed = false;
    if (!sameCard() || player.index.head->zones != 127 || player.index.head->programs != 11)
        return false;
    closeAll();
    palette::reset(player, R12_PAGES, wet);
    palette::Starts s;
    unsigned base = card::reads, start = time_us_32();
    if (!palette::prepare(
            player, rolling, share,
            [](Request q, uint8_t *dst) {
                if (!fetch(q, bytes, true))
                    return false;
                memcpy(dst, bytes, q.size);
                return true;
            },
            s))
        return false;
    player.cache.setGrid(player.index, split);
    armed = true;
    print("armed us=%u sectors=%u attacks=%u compact=%u bytes=%u prefix=%u "
          "rolling=%u split=%u\n",
          time_us_32() - start, card::reads - base, s.attacks, s.compact, s.bytes, s.us, rolling,
          split);
    return true;
}
static bool play(unsigned which, unsigned count, unsigned blocks, bool reference) {
    if (!armed || !sameCard() || which >= palette::Pieces || !count || count > 8 || !blocks ||
        blocks > 6000)
        return false;
    armed = false;
    piece = palette::Piece(which);
    goal = blocks;
    keys = count;
    out = {};
    out.digest = ~0u;
    memset(regionHits, 0, sizeof(regionHits));
    unsigned base = card::reads;
    bool ok = true;
    if (reference) {
        // Same MIDI and VM. Block until every requested buffer is healthy.
        // Use the independent file path in the untimed comparison.
        while (out.blocks < goal) {
            palette::event(player, piece, keys, out.blocks);
            unsigned budget = 128;
            while (player.request())
                if (!--budget || !service(false))
                    return false;
            render();
        }
        out.firstPCM = 0;
        closeAll();
    } else {
        playing = true;
        origin = deadline = time_us_64() + 100;
        if (hardware_alarm_set_target(0, from_us_since_boot(origin)))
            hardware_alarm_force_irq(0);
        const auto timeout = origin + goal * 1800u + 500000;
        while (playing)
            if (uart_is_readable(uart0) || time_us_64() > timeout || !service(true)) {
                ok = false;
                break;
            }
        playing = false;
        hardware_alarm_cancel(0);
    }
    if (!ok || out.blocks != goal)
        return false;
    const auto &c = player.stats;
    print("render first=%u pcmBlock=%u max=%u jitter=%u late=%u firstLate=%u "
          "gaps=%u missing=%u at=%u "
          "layers=%u attacks=%u releases=%u clips=%u steals=%u dropped=%u "
          "regions=%u pages=%u "
          "bytes=%u sectors=%u longest=%u later=%u wrap=%u wrapped=%u pcm=%08x\n",
          out.firstPCM, out.firstBlock, out.cost, out.latest, out.late, out.firstLate, c.starved,
          c.missing, out.firstGap, c.peakVoices, c.attacks, c.releases, c.clipped, c.steals,
          c.dropped, out.regions, out.pages, out.bytes, card::reads - base, out.longest,
          out.quietPages, out.firstWrap, __builtin_popcount(out.voicesWrapped), ~out.digest);
    return true;
}
static bool experiment(char *c) {
    if (!strcmp(c, "compare"))
        return compare();
    if (!strncmp(c, "arm ", 4) || !strncmp(c, "run ", 4)) {
        unsigned v[4];
        char *arg = c + 3;
        for (auto &x : v)
            x = strtoul(arg, &arg, 10);
        if (*arg)
            return false;
        return c[0] == 'a' ? arm(v[0], v[1], v[2], v[3]) : play(v[0], v[1], v[2], v[3]);
    }
    return false;
}
