// Constrain each request to the original sample file, including fragmented files.
// Sector bindings belong to this mount. No browser-supplied sector is accepted.
#include "instrument.hpp"
#include "hardware/sync.h"
#include "hardware/timer.h"
namespace trial {
using namespace samples;
alignas(4) static uint8_t packet[16384];
static unsigned received;
static Instrument player;
struct Run {
    unsigned first, count;
};
struct Mapping {
    unsigned start, count;
};
static Mapping maps[64];
static Run runs[256];
static unsigned used;
static uint8_t boundCid[16];
static bool valid;

static FIL handles[4];
static int slots[4] = {-1, -1, -1, -1};
static unsigned turn;
static void closeAll() {
    for (int i = 0; i < 4; i++)
        if (slots[i] != -1) {
            f_close(handles + i);
            slots[i] = -1;
        }
    turn = 0;
}
static const char *localPath(const char *rel) {
    static char path[816];
    if (!strncmp(rel, "miniMIDI/", 9))
        return rel;
    // The local folder chooser strips the selected root.
    if (strlen(rel) > 768)
        return "";
    snprintf(path, sizeof(path), "%s%s",
             !strncmp(rel, "Samples/", 8) ? "miniMIDI/" : "miniMIDI/Samples/", rel);
    return path;
}
static bool bind(const Index &idx) {
    used = 0;
    closeAll();
    if (idx.head->files > 64)
        return false;
    for (unsigned i = 0; i < idx.head->files; i++) {
        auto source = idx.files[i];
        const char *path = localPath(idx.text(source.name));
        if (strncmp(path, "miniMIDI/", 9) || !allowed(path))
            return false;
        unsigned n, sum;
        if (!fingerprint(path, n, sum) || n != source.size || sum != source.crc)
            return false;
        DWORD chain[514];
        chain[0] = 514;
        if (f_open(&file, path, FA_READ))
            return false;
        file.cltbl = chain;
        auto err = f_lseek(&file, CREATE_LINKMAP);
        f_close(&file);
        if (err || chain[0] < 4 || chain[0] > 514)
            return false;
        const unsigned start = used;
        uint64_t mapped = 0;
        for (unsigned j = 1; j + 1 < chain[0]; j += 2) {
            unsigned cluster = chain[j + 1];
            if (cluster < 2 || cluster >= fs.n_fatent || !chain[j] ||
                chain[j] > fs.n_fatent - cluster || used >= 256)
                return false;
            uint64_t lba = fs.database + uint64_t(cluster - 2) * fs.csize;
            uint64_t size = uint64_t(chain[j]) * fs.csize;
            if (lba + size > card::sectors)
                return false;
            runs[used++] = {unsigned(lba), unsigned(size)};
            mapped += size;
        }
        if (mapped * 512 < n)
            return false;
        maps[i] = {start, used - start};
    }
    memcpy(boundCid, card::cid, 16);
    return true;
}
static bool sameCard() {
    uint8_t id[16];
    bool ok = !card::cmd<10>() && card::block(id, 16) && !memcmp(id, boundCid, 16);
    card::drop();
    if (!ok)
        valid = false;
    return ok;
}
// The private staging buffer holds at most five sectors. Never hand a voice
// the bytes before its requested start, past its range or from a partial fill.
static bool direct(Request q, uint8_t *out) {
    if (q.size > PageBytes || out != bytes)
        return false;
    auto m = maps[q.file];
    unsigned sector = q.offset >> 9, offset = q.offset & 511;
    unsigned left = (offset + q.size + 511) >> 9;
    for (unsigned i = m.start; i < m.start + m.count; ++i) {
        auto r = runs[i];
        if (sector >= r.count) {
            sector -= r.count;
            continue;
        }
        unsigned n = std::min(left, r.count - sector);
        if (disk_read(0, out, r.first + sector, n))
            return false;
        left -= n;
        if (!left) {
            memmove(bytes, bytes + offset, q.size);
            return true;
        }
        out += n * 512;
        sector = 0;
    }
    return false;
}
static bool fetch(Request q, uint8_t *out, bool raw) {
    const Index &idx = player.index;
    if (!valid || q.file >= idx.head->files || q.offset > idx.files[q.file].size ||
        q.size > idx.files[q.file].size - q.offset)
        return false;
    if (raw)
        return direct(q, out);
    unsigned h = 0;
    while (h < 4 && slots[h] != int(q.file))
        ++h;
    if (h == 4) {
        h = (turn++) % 4;
        if (slots[h] != -1)
            f_close(handles + h);
        slots[h] = -1;
        if (f_open(handles + h, localPath(idx.text(idx.files[q.file].name)), FA_READ))
            return false;
        slots[h] = int(q.file);
    }
    UINT n;
    return !f_lseek(handles + h, q.offset) && !f_read(handles + h, out, q.size, &n) && n == q.size;
}
#ifdef R14
#include "../r14/bench.hpp"
#else
static unsigned pages, maxRead, sourceBytes;
static unsigned hist[128];
static uint16_t latency[768];
static bool primeLive(unsigned maxRolling = R12_PAGES) {
    // At most lookahead * active voices plus one replacement can be useful.
    const unsigned rolling = std::min(maxRolling, player.cache.count / 2);
    return player.cache.prime(player.index, rolling, [](Request q, uint8_t *dst) {
        if (!fetch(q, bytes, true))
            return false;
        memcpy(dst, bytes, q.size);
        sourceBytes += q.size;
        return true;
    });
}
static bool refill(bool raw, bool pin = false) {
    auto q = player.cache.request;
    unsigned t = time_us_32();
    if (!fetch(q, bytes, raw))
        return false;
    unsigned elapsed = time_us_32() - t;
    maxRead = std::max(maxRead, elapsed);
    hist[std::min(127u, elapsed / 250)]++;
    if (pages < 768)
        latency[pages] = std::min(65535u, elapsed);
    pages++;
    sourceBytes += q.size;
    auto irq = save_and_disable_interrupts();
    bool ok = player.cache.supply(bytes, q.size, pin);
    restore_interrupts(irq);
    return ok;
}
static unsigned percentile(unsigned pct) {
    unsigned n = 0;
    for (unsigned i = 0; i < 128; i++) {
        n += hist[i];
        if (n * 100 >= pct * pages)
            return (i + 1) * 250;
    }
    return 0;
}
static unsigned ticks, goal, latest, late, worstCost, firstMissing, firstSound, digest, score;
static uint64_t deadline;
static volatile bool playing;
static uint32_t firstHash;
static uint64_t started;
static unsigned startedAt;
static void playBlock(unsigned alarm) {
    unsigned t = time_us_32();
    if (!playing)
        return;
    if (score == 2 && ticks && ticks % 94 == 0) {
        constexpr uint8_t beat[] = {36, 42, 38, 42, 36, 36, 38, 46};
        constexpr uint8_t velocity[] = {112, 65, 58, 87, 72, 48, 119, 108};
        player.off(beat[(ticks / 94 - 1) % 8]);
        player.note(beat[ticks / 94 % 8], velocity[ticks / 94 % 8]);
    }
    if (score == 1) {
        switch (ticks) {
        case 188:
            player.midi(176, 64, 127);
            player.off(60);
            break;
        case 224:
            player.note(60, 50);
            break;
        case 275:
            player.midi(176, 64, 0);
            break;
        case 380:
            player.off(60);
            break;
        case 460:
            player.select(1);
            player.note(75, 110);
            break;
        case 625:
            player.off(75);
            player.midi(176, 74, 40);
            break;
        case 702:
            player.note(75, 90);
            break;
        case 820:
            player.off(75);
            break;
        }
    }
    player.tick();
    if (!firstSound)
        for (unsigned j = 0; j < Block; j++)
            if (player.left[j] || player.right[j]) {
                firstSound = t - startedAt + 1;
                break;
            }
    digest = update(digest, reinterpret_cast<uint8_t *>(player.left), 128);
    digest = update(digest, reinterpret_cast<uint8_t *>(player.right), 128);
    if (!ticks)
        firstHash = ~digest;
    if (!firstMissing && player.stats.starved)
        firstMissing = ticks + 1;
    unsigned end = time_us_32();
    worstCost = std::max(worstCost, end - t);
    latest = std::max(latest, t - unsigned(deadline));
    ++ticks;
    deadline = started + (ticks * 4000u) / 3;
    if (int(end - unsigned(deadline)) > 0) {
        ++late;
        // Leave room to service the card after an overrun. Mark this run as failed.
        const unsigned slip = end - unsigned(deadline) + 64;
        started += slip;
        deadline += slip;
    }
    if (ticks >= goal) {
        playing = false;
        return;
    }
    // Count each missed deadline and keep the original sample clock.
    if (hardware_alarm_set_target(alarm, from_us_since_boot(deadline)))
        hardware_alarm_force_irq(alarm);
}
static bool play(unsigned program, unsigned key, unsigned voices, unsigned blocks, unsigned flags,
                 unsigned capacity) {
    if (program >= player.index.head->programs || voices < 1 || voices > 8 || key > 127 || blocks < 2 ||
        blocks > 6000 || !sameCard())
        return false;
    closeAll();
    bool raw = flags & 1;
    player.silence();
    player.cache.clear(capacity);
    player.stats = {};
    player.serial = 0;
    player.seed = 72343;
    for (auto &fx : player.fx)
        fx = studio::FxImage::ember();
    player.wet = flags & 4;
    player.limit = (flags & 256) ? 6 : 16;
    player.headroom = flags & 512 ? 2 : 0;
    player.select(program);
    player.lookahead = (flags & 16) ? 2 : 5;
    score = (flags & 64) ? 2 : bool(flags & 8);
    if (score == 1 && player.index.head->programs < 2)
        return false;
    unsigned base = card::reads;
    auto t = time_us_32();
    pages = sourceBytes = maxRead = 0;
    const int intervals[8] = {0, 4, 7, 12, -5, -12, 16, 19};
    if (flags & 128) {
        if (!primeLive())
            return false;
    } else if (flags & 2) {
        for (unsigned i = 0; i < player.index.head->zones; i++) {
            const auto &z = player.index.zones[i];
            if (player.cache.pinned + 16 >= player.cache.count)
                break;
            if (score != 1 &&
                (i < player.preset->first || i >= player.preset->first + player.preset->count))
                continue;
            if (flags & 32) {
                // Prepare a known group of keys and all their velocity / take variants.
                bool wanted =
                    score == 1 && i >= player.index.programs[1].first && 75 >= z.lo && 75 <= z.hi;
                if (i >= player.preset->first && i < player.preset->first + player.preset->count)
                    for (unsigned k = 0; k < voices; k++) {
                        int note = int(key) + intervals[k];
                        wanted |= note >= z.lo && note <= z.hi;
                    }
                if (!wanted)
                    continue;
                unsigned edge = PageBytes / z.stride() - z.lead();
                if (player.cache.need(z, edge) && !refill(raw, true))
                    return false;
            }
            if (player.cache.need(z, 0) && !refill(raw, true))
                return false;
            if (z.loop && player.cache.need(z, z.begin) && !refill(raw, true))
                return false;
        }
    }
    unsigned prep = time_us_32() - t;
    startedAt = time_us_32();

    for (unsigned k = 0; k < voices; k++)
        player.note(key + intervals[k], 100);
    if (!player.active())
        return false;
    if (!(flags & 2))
        for (unsigned k = 0; k < 16 * voices && player.request(); ++k)
            if (!refill(raw))
                return false;
    unsigned setupReads = card::reads - base, live = card::reads;
    unsigned setupBytes = sourceBytes;
    firstSound = pages = sourceBytes = maxRead = ticks = late = latest = worstCost = firstMissing = 0;
    memset(hist, 0, sizeof(hist));
    digest = ~0u;
    goal = blocks;
    playing = true;
    started = deadline = time_us_64() + 100;
    if (hardware_alarm_set_target(0, from_us_since_boot(deadline)))
        hardware_alarm_force_irq(0);
    bool ok = true;
    while (playing) {
        auto irq = save_and_disable_interrupts();
        bool need = player.request();
        restore_interrupts(irq);
        if (need && !refill(raw)) {
            ok = false;
            break;
        }
        if (time_us_64() > started + uint64_t(blocks) * 1334 + 200000) {
            ok = false;
            break;
        }
        if (!need)
            busy_wait_us_32(24);
    }
    playing = false;
    hardware_alarm_cancel(0);
    closeAll();
    if (!ok || ticks != goal)
        return false;
    auto c = player.stats;
    print("ok pre=%u preB=%u preS=%u first=%u max=%u jitter=%u late=%u gaps=%u missing=%u at=%u "
          "layers=%u attacks=%u releases=%u clips=%u steals=%u dropped=%u coverage=%u pages=%u "
          "bytes=%u sectors=%u p50=%u p99=%u longest=%u pcm=%08x head=%08x\n",
          prep, setupBytes, setupReads, firstSound, worstCost, latest, late, c.starved, c.missing,
          firstMissing, c.peakVoices, c.attacks, c.releases, c.clipped, c.steals, c.dropped,
          player.cache.startCount, pages, sourceBytes, card::reads - live, percentile(50),
          percentile(99), maxRead, ~digest, firstHash);
    return true;
}
#endif
static void command(char *c) {
#ifdef R14
    if (!strcmp(c, "begin") || !strcmp(c, "verify"))
        armed = false;
    if (valid && experiment(c))
        return;
#else
    if (!strcmp(c, "trace")) {
        unsigned n = std::min(768u, pages);
        print("pages %u %u\n", n, pages);
        for (unsigned j = 0; j < n; j++)
            print("%u\n", latency[j]);
        return;
    }
#endif
    if (!strcmp(c, "begin")) {
        valid = false;
        received = 0;
        print("ready\n");
        return;
    }
    if (!strncmp(c, "add ", 4)) {
        size_t n = strlen(c + 4);
        if (!valid && n % 2 == 0 && received + n / 2 <= sizeof(packet)) {
            for (unsigned i = 4; c[i]; i += 2) {
                char word[3] = {c[i], c[i + 1], 0};
                packet[received++] = strtoul(word, nullptr, 16);
            }
            print("ok %u\n", received);
            return;
        }
    }
    if (!strcmp(c, "verify")) {
        unsigned t = time_us_32();
        valid = player.load(packet, received) && bind(player.index);
        if (valid) {
            print("ready files=%u zones=%u extents=%u verify=%u state=%u\n", player.index.head->files,
                  player.index.head->zones, used, time_us_32() - t, sizeof(player));
            return;
        }
    }
    if (!strncmp(c, "burst ", 6)) {
        card::burst = c[6] == '1';
        print("ok\n");
        return;
    }
    if (!strncmp(c, "dma ", 4)) {
        card::useDma = c[4] == '1';
        print("ok\n");
        return;
    }
    if (!strcmp(c, "speed")) {
        card::speed = spi_set_baudrate(spi1, 21000000);
        print("spi=%u\n", card::speed);
        return;
    }
#ifdef R14
    print("ERR trial valid=%u ready=%u errors=%u\n", valid, card::ready, card::failures);
#else
    if (valid && !strncmp(c, "play ", 5)) {
        unsigned v[6];
        char *arg = c + 4;
        for (auto &x : v)
            x = strtoul(arg, &arg, 10);
        if (play(v[0], v[1], v[2], v[3], v[4], v[5]))
            return;
    }
    print("ERR trial valid=%u ready=%u errors=%u ticks=%u worst=%u pages=%u last=%u\n", valid,
          card::ready, card::failures, ticks, worstCost, pages, card::command);
#endif
}
} // namespace trial
