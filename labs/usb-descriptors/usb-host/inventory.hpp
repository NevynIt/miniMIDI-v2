#pragma once
#include "audio.hpp"
#include "patchbay.hpp"
#include "../src/full_speed.hpp"

// Core 0 owns the table. The class driver supplies one complete configuration
// and forwards completions by lease, never by USB address alone.
namespace bridge::inventory {
constexpr unsigned maxDevices = 6, maxMidi = 4, maxOptions = 36, maxStreams = 16;
constexpr unsigned maxPipes = 12, pageBytes = 256, pages = 32, periodicNs = 900000;
enum class Kind : Byte { MidiIn, MidiOut, AudioIn, AudioOut, Storage, Panel };
enum class Result : Byte {
    Ok,
    BadConfig,
    Occupied,
    Devices,
    Options,
    Gone,
    Conflict,
    Owner,
    Slots,
    Midi,
    Pipes,
    Bus,
    Memory,
    Transport
};
struct Option {
    Kind kind{};
    Byte itf{}, alt{}, ep{}, second{}, cable{}, channels{}, width{}, bits{}, feedback{};
    uint16_t packet{};
    uint32_t rate{};
    bool audio() const { return kind == Kind::AudioIn || kind == Kind::AudioOut; }
    bool midi() const { return kind == Kind::MidiIn || kind == Kind::MidiOut || kind == Kind::Panel; }
    unsigned buffers() const {
        if (audio())
            return (4u * packet + pageBytes - 1) / pageBytes;
        if (kind == Kind::Storage)
            return 2048 / pageBytes;
        return kind == Kind::Panel ? 2 : 1;
    }
};
struct Node {
    uint32_t path{}, epoch{};
    uint16_t vid{}, pid{}, size{};
    Byte address{}, count{}, skipped{};
    Option options[maxOptions]{};
    bool add(Option opt) {
        if (count == maxOptions)
            return false;
        options[count++] = opt;
        return true;
    }
};
inline unsigned word(Bytes d, unsigned i) {
    return d[i] + 256u * d[i + 1];
}

// Validate the variable-length envelope once, before inspecting any slice.
inline bool valid(Bytes b) {
    if (b.size() < 9 || b.size() > 1024 || b[0] != 9 || b[1] != 2 || word(b, 2) != b.size() || !b[4])
        return false;
    unsigned interfaces = 0, left = 0;
    uint32_t endpoints = 0;
    bool seen = false;
    uint32_t numbers[8]{};
    Byte index = 0, alt = 0;
    for (auto d = b.subspan(9); !d.empty(); d = d.subspan(d[0])) {
        if (d.size() < 2 || d[0] < 2 || d[0] > d.size())
            return false;
        if (d[1] == 2)
            return false;
        if (d[1] == 4) {
            if (d[0] < 9 || left)
                return false;
            if (!d[3]) {
                auto& group = numbers[d[2] / 32];
                auto bit = 1u << (d[2] % 32);
                if (group & bit)
                    return false;
                group |= bit;
                ++interfaces;
            } else if (!seen || index != d[2] || d[3] <= alt)
                return false;
            index = d[2];
            alt = d[3];
            seen = true;
            left = d[4];
            endpoints = 0;
        } else if (d[1] == 5) {
            if (!left || d[0] < 7 || !(d[2] & 15) || (d[2] & 112) || !word(d, 4) || word(d, 4) > 1023)
                return false;
            uint32_t bit = 1u << ((d[2] & 15) + ((d[2] & 128) ? 16 : 0));
            if (endpoints & bit)
                return false;
            endpoints |= bit;
            --left;
        }
    }
    return !left && interfaces == b[4];
}

// The interface numbers of an input slice can start at any value inside a
// complete config. MIDI jack counts belong to endpoints, not to the device.
inline Result inspectBulk(Node& n, Bytes group) {
    const bool midi = group[5] == 1 && group[6] == 3 && !group[7];
    const bool disk = group[5] == 8 && group[6] == 6 && group[7] == 0x50;
    if (group[3] || !(midi || disk))
        return Result::Ok;
    Pair pair = inspect(group, [](auto...) {});
    Byte in = 0, out = 0;
    uint16_t peak = 0;
    unsigned cables = 0;
    for (auto d = group; !d.empty(); d = d.subspan(d[0])) {
        if (d[1] == 5) {
            if ((d[3] & 3) != 2 || word(d, 4) > 64 || word(d, 4) % 4)
                return Result::BadConfig;
            auto& target = (d[2] & 128) ? in : out;
            if (target)
                return Result::BadConfig;
            target = d[2];
            peak = std::max(peak, uint16_t(word(d, 4)));
        } else if (midi && d[1] == 37) {
            if (d[0] < 4 || d[2] != 1 || !d[3] || d[3] > 16 || d[3] + 4 > d[0])
                return Result::BadConfig;
            ++cables;
        }
    }
    if (disk) {
        if (!in || !out)
            return Result::BadConfig;
        Option o{Kind::Storage, group[2], 0, in, out};
        o.packet = peak;
        return n.add(o) ? Result::Ok : Result::Options;
    }
    if (!pair.valid || (!in && !out) || cables != group[4] || (in && !pair.rxCables) ||
        (out && !pair.txCables))
        return Result::BadConfig;
    const bool apc = Patchbay::verified({n.vid, n.pid, n.path}, pair);
    for (bool rx : {true, false}) {
        unsigned count = rx ? pair.rxCables : pair.txCables;
        for (unsigned c = 0; c < count; c++) {
            if (apc && c == 1)
                continue;
            Option o{rx ? Kind::MidiIn : Kind::MidiOut, group[2], 0, rx ? in : out, 0, Byte(c)};
            o.packet = rx ? pair.inSize : pair.outSize;
            if (!n.add(o))
                return Result::Options;
        }
    }
    if (apc) {
        Option o{Kind::Panel, group[2], 0, in, out, 1};
        o.packet = peak;
        if (!n.add(o))
            return Result::Options;
    }
    return Result::Ok;
}
inline Result discover(Node& n, Bytes config, unsigned clockHz) {
    if (!valid(config))
        return Result::BadConfig;
    n.size = uint16_t(config.size());
    for (auto rest = config.subspan(9); !rest.empty();) {
        auto group = rest;
        do {
            rest = rest.subspan(rest[0]);
        } while (!rest.empty() && rest[1] != 4);
        if (group[1] != 4)
            continue;
        auto r = inspectBulk(n, group.first(group.size() - rest.size()));
        if (r != Result::Ok)
            return r;
    }
    Catalog audio;
    audio.scan(config);
    n.skipped = Byte(audio.rejected);
    for (unsigned i = 0; i < audio.count; ++i) {
        auto& m = audio.modes[i];
        if (m.protocol && (!audio.clock || audio.multipleClocks || clockHz != m.rate)) {
            if ((clockHz != 44100 && clockHz != 48000) || audio.multipleClocks || !audio.clock)
                ++n.skipped;
            continue;
        }
        Option o{m.ep & 128 ? Kind::AudioIn : Kind::AudioOut,
                 m.itf,
                 m.alt,
                 m.ep,
                 m.feedback,
                 0,
                 Byte(m.fmt.channels),
                 Byte(m.fmt.width),
                 Byte(m.fmt.bits),
                 m.feedbackSize,
                 uint16_t(m.maxBytes),
                 m.rate};
        if (!n.add(o))
            return Result::Options;
    }
    return Result::Ok;
}

struct Stream {
    uint32_t lease{}, epoch{}, mask{}, units{};
    Byte option{};
};
struct Usage {
    unsigned nodes{}, descBytes{}, streams{}, midi{}, pipes{}, bytes{}, ns{}, reserved{};
};
struct Hub {
    Node nodes[maxDevices]{};
    Stream live[maxStreams]{};
    alignas(4) Byte scratch[pages][pageBytes]{};
    uint32_t next{}, used{}, panel{}, stale{};
    // Optional transport gate. The R50 PIO backend has 64-byte packet staging.
    // A planning replay can model full-speed data without claiming that support.
    // A zero-initialized Hub lives in BSS. Avoid a 12 KiB flash initializer.
    bool fullSpeedPlan{};
    unsigned packetLimit() const { return fullSpeedPlan ? 1023u : 64u; }
    uint32_t issue() {
        do {
            ++next;
        } while (!next);
        return next;
    }
    const Node* find(uint32_t epoch) const {
        for (auto& n : nodes)
            if (epoch && n.epoch == epoch)
                return &n;
        return nullptr;
    }
    const Stream* active(uint32_t epoch, unsigned option) const {
        for (auto& s : live)
            if (s.lease && epoch == s.epoch && option == s.option)
                return &s;
        return nullptr;
    }
    Result attach(uint32_t path, Byte addr, uint16_t vid, uint16_t pid, Bytes cfg, unsigned clockHz,
                  uint32_t& epoch) {
        epoch = 0;
        if (!path || !addr || addr > 127)
            return Result::BadConfig;
        Node* free = nullptr;
        for (auto& n : nodes) {
            if (n.address == addr || n.path == path)
                return Result::Occupied;
            if (!n.epoch && !free)
                free = &n;
        }
        if (!free)
            return Result::Devices;
        // Parse in an unpublished slot. Failure commits no state or resources.
        free->vid = vid;
        free->pid = pid;
        free->path = path;
        auto r = discover(*free, cfg, clockHz);
        if (r != Result::Ok) {
            *free = {};
            return r;
        }
        free->address = addr;
        epoch = free->epoch = issue();
        return Result::Ok;
    }
    Usage usage() const {
        Usage u;
        for (auto& n : nodes) {
            if (!n.epoch)
                continue;
            ++u.nodes;
            u.descBytes += n.size;
            for (auto& s : live)
                if (s.epoch == n.epoch)
                    charge(u, n, n.options[s.option], &s);
        }
        return u;
    }
    // A pair of jacks on the same MIDI endpoint uses one pipe. Multiple
    // endpoints on a MIDIStreaming interface consume one class-driver slot.
    void charge(Usage& u, const Node& n, const Option& o, const Stream* stop = nullptr) const {
        ++u.streams;
        u.reserved += o.buffers() * pageBytes;
        if (o.audio()) {
            u.bytes += o.packet + o.feedback;
            u.ns += mm::transactionNs(o.packet, (o.ep & 128) ? 7268 : 6265);
            if (o.feedback)
                u.ns += mm::transactionNs(o.feedback, 7268);
        }
        bool newMidi = o.midi(), primary = true, other = o.second != 0;
        if (newMidi)
            for (auto& s : live) {
                if (&s == stop)
                    break;
                if (s.epoch != n.epoch)
                    continue;
                auto& prev = n.options[s.option];
                if (prev.itf != o.itf)
                    continue;
                newMidi = false;
                if (o.ep == prev.ep || o.ep == prev.second)
                    primary = false;
                if (o.second == prev.ep || o.second == prev.second)
                    other = false;
            }
        u.midi += newMidi;
        u.pipes += unsigned(primary) + unsigned(other);
    }
    Result eligible(uint32_t epoch, unsigned index) const {
        const Node* n = find(epoch);
        if (!n || index >= n->count)
            return Result::Gone;
        auto& o = n->options[index];
        if (o.kind == Kind::Panel && panel)
            return Result::Owner;
        if (o.packet > packetLimit())
            return Result::Transport;
        for (auto& s : live)
            if (s.epoch == epoch) {
                auto& prev = n->options[s.option];
                if (s.option == index)
                    return Result::Conflict;
                if (o.midi() && prev.midi() && o.itf == prev.itf)
                    continue;
                if (o.itf == prev.itf || o.ep == prev.ep || o.ep == prev.second ||
                    (o.second && (o.second == prev.ep || o.second == prev.second)))
                    return Result::Conflict;
            }
        auto u = usage();
        charge(u, *n, o);
        if (u.streams > maxStreams)
            return Result::Slots;
        if (u.midi > maxMidi)
            return Result::Midi;
        if (u.pipes > maxPipes)
            return Result::Pipes;
        if (u.bytes > budget || u.ns > periodicNs)
            return Result::Bus;
        if (u.reserved > sizeof scratch)
            return Result::Memory;
        return Result::Ok;
    }
    Result open(uint32_t epoch, unsigned index, uint32_t& lease) {
        lease = 0;
        auto r = eligible(epoch, index);
        if (r != Result::Ok)
            return r;
        auto& o = find(epoch)->options[index];
        for (auto& s : live)
            if (!s.lease) {
                uint32_t mask = 0;
                auto need = o.buffers();
                for (unsigned i = 0; i < pages && need; i++)
                    if (!(used & (1u << i))) {
                        mask |= 1u << i;
                        --need;
                    }
                if (need)
                    return Result::Memory;
                used |= mask;
                lease = issue();
                s = {lease, epoch, mask, 0, Byte(index)};
                if (o.kind == Kind::Panel)
                    panel = lease;
                return Result::Ok;
            }
        return Result::Slots;
    }
    // Called after the transport has cancelled DMA / stopped scheduling.
    // Leases also fence any already queued completion for a previous stream.
    Result close(uint32_t lease) {
        for (auto& s : live)
            if (lease && s.lease == lease) {
                if (panel == lease)
                    panel = 0;
                for (unsigned i = 0; i < pages; i++)
                    if (s.mask & (1u << i))
                        std::memset(scratch[i], 0, pageBytes);
                used &= ~s.mask;
                s = {};
                return Result::Ok;
            }
        return Result::Gone;
    }
    Result detach(uint32_t epoch) {
        for (auto& n : nodes)
            if (epoch && epoch == n.epoch) {
                for (auto& s : live)
                    if (s.epoch == epoch)
                        close(s.lease);
                n = {};
                return Result::Ok;
            }
        return Result::Gone;
    }
    // The returned view is valid only for this foreground operation. Recheck
    // the lease on every completion, including after a close and reopen.
    std::span<Byte> page(uint32_t lease, unsigned logical) {
        for (auto& stream : live)
            if (lease && lease == stream.lease) {
                for (unsigned i = 0; i < pages; ++i)
                    if (stream.mask & (1u << i)) {
                        if (!logical)
                            return scratch[i];
                        --logical;
                    }
                break;
            }
        return {};
    }
    bool complete(uint32_t lease, unsigned units) {
        for (auto& s : live)
            if (lease && s.lease == lease) {
                s.units += units;
                return true;
            }
        ++stale;
        return false;
    }
};
} // namespace bridge::inventory
