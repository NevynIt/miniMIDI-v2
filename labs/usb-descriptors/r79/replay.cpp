// Desktop and browser adapters only. The firmware-facing table is inventory.hpp.
#include "traffic.hpp"
#include <sstream>
#include <string_view>
#ifndef __EMSCRIPTEN__
#include <iostream>
#endif
namespace replay {
using std::string_view;
const char* reason(Result result) {
    static constexpr const char* names[] = {"ok",
                                            "Invalid configuration",
                                            "Port or address in use",
                                            "Six devices attached",
                                            "Too many options",
                                            "Stale handle",
                                            "Interface already in use",
                                            "Another APC owns feedback",
                                            "No stream slots",
                                            "Four MIDI interfaces in use",
                                            "No transfer pipes",
                                            "Periodic budget exceeded",
                                            "Buffer pool full",
                                            "64 B packet limit"};
    return names[unsigned(result)];
}
const char* kind(const Option& o) {
    constexpr const char* labels[] = {"MIDI IN", "MIDI OUT", "Audio IN", "Audio OUT", "Storage", "APC panel"};
    return labels[unsigned(o.kind)];
}
struct Replay {
    Hub h;
    uint32_t epoch[7]{}, type[7]{}, now{}, lastRetired{};
    uint32_t started[maxStreams]{};
    Traffic traffic[maxStreams]{};
    unsigned addr = 1;
    std::ostringstream events;
    unsigned rows{};
    Replay() { h.fullSpeedPlan = true; }
    int slot(uint32_t token) const {
        for (int i = 0; i < 7; ++i)
            if (token && epoch[i] == token)
                return i;
        return -1;
    }
    const Node* device(int i) const { return i >= 0 && i < 7 ? h.find(epoch[i]) : nullptr; }
    static void describe(std::ostream& out, const Option& o) {
        out << R"("kind":")" << kind(o) << R"(","interface":)" << +o.itf << R"(,"alt":)" << +o.alt
            << R"(,"ep":)" << +o.ep << R"(,"ep2":)" << +o.second << R"(,"cable":)" << +o.cable
            << R"(,"packet":)" << o.packet << R"(,"feedback":)" << +o.feedback << R"(,"channels":)"
            << +o.channels << R"(,"bits":)" << +o.bits << R"(,"width":)" << +o.width << R"(,"hz":)" << o.rate;
    }
    void usage(std::ostream& out) const {
        auto u = h.usage();
        out << R"("ms":)" << now << R"(,"devices":)" << u.nodes << R"(,"descriptorBytes":)" << u.descBytes
            << R"(,"streams":)" << u.streams << R"(,"pipes":)" << u.pipes << R"(,"midiInterfaces":)" << u.midi
            << R"(,"bufferBytes":)" << u.reserved << R"(,"bytesPerMs":)" << u.bytes << R"(,"periodicNs":)"
            << u.ns << R"(,"packetLimit":)" << h.packetLimit() << R"(,"stale":)" << h.stale;
    }
    void event(const char* action, Result r, int port = -1, uint32_t id = 0, const Option* opt = nullptr,
               const Node* node = nullptr, const bridge::Packet* led = nullptr) {
        if (rows++)
            events << ',';
        events << '{';
        usage(events);
        auto n = node ? node : device(port);
        events << R"(,"op":")" << action << R"(","result":")" << reason(r) << R"(","port":)" << port
               << R"(,"path":)" << (port >= 0 && port < 7 ? sockets[port] : 0) << R"(,"lease":)" << id;
        if (n)
            events << R"(,"epoch":)" << n->epoch << R"(,"addr":)" << +n->address << R"(,"vid":)" << n->vid
                   << R"(,"pid":)" << n->pid << R"(,"options":)" << +n->count;
        if (n && string_view(action) == "plug" && r == Result::Ok) {
            events << R"(,"available":[)";
            for (unsigned j = 0; j < n->count; ++j) {
                if (j)
                    events << ',';
                events << '{';
                describe(events, n->options[j]);
                events << '}';
            }
            events << ']';
        }
        if (led)
            events << R"(,"ledPacket":[)" << +led->header << ',' << +led->status << ',' << +led->a << ','
                   << +led->b << ']';
        if (opt) {
            events << ',';
            describe(events, *opt);
        }
        events << R"(,"active":[)";
        bool comma = false;
        for (auto& s : h.live)
            if (s.lease) {
                auto& target = *h.find(s.epoch);
                if (comma)
                    events << ',';
                comma = true;
                events << R"({"lease":)" << s.lease << R"(,"epoch":)" << s.epoch << R"(,"path":)"
                       << target.path << R"(,"units":)" << s.units << ',';
                auto& tap = traffic[&s - h.live];
                events << R"("payloadBytes":)" << tap.bytes << R"(,"fnv32":)" << tap.hash << ',';
                describe(events, target.options[s.option]);
                events << '}';
            }
        events << "]}";
    }
    void plug(unsigned port, unsigned fixture, const Fixture& f) {
        if (port >= 7)
            return event("plug", Result::BadConfig);
        Node attempted{};
        attempted.vid = f.vid;
        attempted.pid = f.pid;
        if (!epoch[port] && h.usage().nodes == maxDevices)
            return event("plug", Result::Devices, port, 0, nullptr, &attempted);
        for (unsigned tries = 0; tries < maxDevices + 1; ++tries) {
            if (addr > maxDevices)
                addr = 1;
            bool busy = false;
            for (auto& n : h.nodes)
                busy |= n.address == addr;
            if (!busy)
                break;
            ++addr;
        }
        uint32_t token;
        auto r = h.attach(sockets[port], Byte(addr), f.vid, f.pid, f.config, f.clock, token);
        if (r == Result::Ok) {
            epoch[port] = token;
            type[port] = fixture;
            ++addr;
        }
        event("plug", r, port, 0, nullptr, r == Result::Ok ? nullptr : &attempted);
    }
    void plug(unsigned port, unsigned fixture) {
        if (fixture >= std::size(fixtures))
            return event("plug", Result::BadConfig);
        plug(port, fixture, fixtures[fixture]);
    }
    void custom(unsigned port, unsigned ids, unsigned hz, string_view hex) {
        Byte data[1024]{};
        unsigned n = 0;
        for (char c : hex) {
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
                continue;
            int k = c >= '0' && c <= '9'   ? c - '0'
                    : c >= 'a' && c <= 'f' ? c - 'a' + 10
                    : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                           : -1;
            if (k < 0 || n == 2 * sizeof data)
                return event("import", Result::BadConfig);
            data[n / 2] = Byte(data[n / 2] * 16 + k);
            ++n;
        }
        if (n % 2)
            return event("import", Result::BadConfig);
        plug(port, std::size(fixtures),
             {"Imported", uint16_t(ids >> 16), uint16_t(ids), hz, "Custom", {data, n / 2}});
    }
    void remove(uint32_t token) {
        int i = slot(token);
        if (i < 0)
            return event("unplug", Result::Gone);
        Node previous = *device(i);
        for (auto& s : h.live)
            if (s.epoch == token)
                lastRetired = s.lease;
        auto r = h.detach(token);
        epoch[i] = 0;
        event("unplug", r, i, 0, nullptr, &previous);
    }
    void open(uint32_t token, unsigned index) {
        auto n = h.find(token);
        uint32_t id;
        auto r = h.open(token, index, id);
        if (id)
            for (unsigned j = 0; j < maxStreams; j++)
                if (h.live[j].lease == id) {
                    started[j] = now;
                    traffic[j] = {};
                }
        event("open", r, slot(token), id, n && index < n->count ? &n->options[index] : nullptr);
    }
    void select(unsigned i, Kind which) {
        if (auto n = device(i))
            for (unsigned k = 0; k < n->count; ++k)
                if (n->options[k].kind == which)
                    return open(n->epoch, k);
        event("open", Result::Gone, i);
    }
    void close(uint32_t id) {
        for (auto& s : h.live)
            if (id && id == s.lease) {
                int i = slot(s.epoch);
                auto& opt = device(i)->options[s.option];
                lastRetired = id;
                return event("close", h.close(id), i, id, &opt);
            }
        event("close", Result::Gone, -1, id);
    }
    void release() {
        for (auto& s : h.live)
            if (s.lease)
                close(s.lease);
        event("release", Result::Ok);
    }
    void late() {
        bool accepted = h.complete(lastRetired, 1);
        event("late", accepted ? Result::Ok : Result::Gone, -1, lastRetired);
    }
    void press(uint32_t lease) {
        for (auto& s : h.live)
            if (lease && s.lease == lease && h.panel == lease) {
                auto& o = h.find(s.epoch)->options[s.option];
                h.complete(lease, 1);
                event("pad", Result::Ok, slot(s.epoch), lease, &o);
                // Replay just pad zero, alternating on and off. Keep the actual
                // panel packet encoder and the two directions separately visible.
                bridge::Patchbay surface;
                surface.visible[0] = s.units % 2 ? 21 : 0;
                surface.sent[0] = s.units % 2 ? 0 : 21;
                bridge::Packet tx{};
                if (surface.leds(&tx, 1) == 1)
                    event("LED", Result::Ok, slot(s.epoch), lease, &o, nullptr, &tx);
                return;
            }
        event("pad", Result::Gone, -1, lease);
    }
    void advance(unsigned ms) {
        ms = std::min(ms, 1000u);
        for (unsigned dt = 1; dt <= ms; ++dt)
            for (unsigned j = 0; j < maxStreams; j++) {
                auto& stream = h.live[j];
                if (stream.lease)
                    traffic[j].frame(h, stream, h.find(stream.epoch)->options[stream.option],
                                     now + dt - started[j]);
            }
        now += ms;
        event("advance", Result::Ok);
    }
    void gate(unsigned limit) {
        for (auto& s : h.live)
            if (s.lease && h.find(s.epoch)->options[s.option].packet > limit)
                return event("limit", Result::Conflict);
        h.fullSpeedPlan = limit > 64;
        event("limit", Result::Ok);
    }
    void rig(unsigned scene) {
        using enum Kind;
        // A new scenario is a fresh replay session. Address order is intentional.
        h = {};
        h.fullSpeedPlan = true;
        now = 0;
        addr = 1;
        lastRetired = 0;
        for (auto& e : epoch)
            e = 0;
        event("reset", Result::Ok);
        if (scene == 0 || scene == 1 || scene == 2) {
            plug(0, 0);
            plug(3, 1);
            plug(2, 2);
            plug(1, 3);
            if (!scene)
                return;
            select(0, AudioOut);
            select(3, AudioIn);
            select(1, Storage);
            select(2, MidiIn);
            select(2, Panel);
            advance(250);
            if (scene == 2) {
                remove(epoch[0]);
                advance(250);
                plug(0, 0);
                late();
                advance(250);
            }
        } else if (scene == 3) {
            plug(0, 4);
            plug(1, 4);
            plug(3, 1);
            select(0, MidiIn);
            select(1, MidiIn);
            select(3, AudioOut);
            advance(250);
            remove(epoch[0]);
            remove(epoch[1]);
            plug(1, 4);
            plug(0, 4);
            select(1, MidiIn);
            late();
            advance(250);
        } else if (scene == 4) {
            plug(0, 0);
            plug(3, 1);
            plug(1, 1);
            for (unsigned i : {3, 1}) {
                select(i, AudioIn);
                select(i, AudioOut);
            }
            advance(250);
            select(0, AudioIn);
        } else if (scene == 5) {
            for (unsigned i = 0; i < 7; i++)
                plug(i, i == 6 ? 4 : i);
        }
    }
    std::string run(string_view action, unsigned a, unsigned b, unsigned c, string_view hex) {
        rows = 0;
        events.str("");
        events.clear();
        if (action == "scene")
            rig(a);
        else if (action == "plug")
            plug(a, b);
        else if (action == "custom")
            custom(a, b, c, hex);
        else if (action == "unplug")
            remove(a);
        else if (action == "open")
            open(a, b);
        else if (action == "close")
            close(a);
        else if (action == "advance")
            advance(a);
        else if (action == "release")
            release();
        else if (action == "limit")
            gate(a ? 64 : 1023);
        else if (action == "late")
            late();
        else if (action == "pad")
            press(a);
        else if (action != "state")
            event("unknown", Result::BadConfig);
        std::ostringstream out;
        out << '{';
        usage(out);
        out << R"(,"panel":)" << h.panel << R"(,"fixedBytes":)" << sizeof(Hub) << R"(,"limits":{"buffers":)"
            << sizeof h.scratch << R"(,"streams":)" << maxStreams << R"(,"devices":)" << maxDevices
            << R"(,"midi":)" << maxMidi << R"(,"bytes":)" << bridge::budget << R"(,"pipes":)" << maxPipes
            << R"(,"ns":)" << periodicNs << R"(},"fixtures":[)";
        for (unsigned i = 0; i < std::size(fixtures); ++i) {
            auto& f = fixtures[i];
            if (i)
                out << ',';
            out << R"({"name":")" << f.name << R"(","source":")" << f.source << R"(","vid":)" << f.vid
                << R"(,"pid":)" << f.pid << '}';
        }
        out << R"(],"ports":[)";
        for (int i = 0; i < 7; i++) {
            if (i)
                out << ',';
            out << R"({"path":)" << sockets[i];
            if (auto n = device(i)) {
                out << R"(,"epoch":)" << n->epoch << R"(,"addr":)" << +n->address << R"(,"fixture":)"
                    << type[i] << R"(,"vid":)" << n->vid << R"(,"pid":)" << n->pid << R"(,"size":)" << n->size
                    << R"(,"skipped":)" << +n->skipped << R"(,"options":[)";
                for (unsigned j = 0; j < n->count; ++j) {
                    if (j)
                        out << ',';
                    auto& o = n->options[j];
                    auto s = h.active(n->epoch, j);
                    out << '{';
                    describe(out, o);
                    out << R"(,"lease":)" << (s ? s->lease : 0) << R"(,"units":)" << (s ? s->units : 0)
                        << R"(,"bufferBytes":)" << o.buffers() * pageBytes << R"(,"status":")"
                        << (s ? "active" : reason(h.eligible(n->epoch, j))) << "\"}";
                }
                out << ']';
            }
            out << '}';
        }
        out << R"(],"events":[)" << events.str() << "]}";
        return out.str();
    }
};
} // namespace replay

extern "C" const char* hubRun(const char* action, unsigned a, unsigned b, unsigned c, const char* hex) {
    static replay::Replay sim;
    static std::string state;
    state = sim.run(action, a, b, c, hex);
    return state.c_str();
}
#ifndef __EMSCRIPTEN__
void compareAudio(unsigned scene, replay::Kind kind, unsigned ms) {
    replay::Replay busy, reference;
    busy.rig(scene);
    reference.plug(3, 1);
    reference.select(3, kind);
    reference.advance(ms);
    for (auto& s : busy.h.live)
        if (s.lease && s.epoch == busy.epoch[3] && busy.device(3)->options[s.option].kind == kind) {
            auto& got = busy.traffic[&s - busy.h.live];
            assert(got.capture.size() == ms * 48 * 4);
            assert(got.capture == reference.traffic[0].capture);
            std::cerr << "scene " << scene << " · " << got.bytes
                      << " PCM bytes match the uninterrupted replay, FNV-1a " << got.hash << '\n';
            return;
        }
    assert(false);
}
int main() {
    compareAudio(2, replay::Kind::AudioIn, 750);
    compareAudio(3, replay::Kind::AudioOut, 500);
    for (unsigned scene = 0; scene <= 5; ++scene) {
        std::cout << hubRun("scene", scene, 0, 0, "") << '\n';
        std::cout << hubRun("release", 0, 0, 0, "") << '\n';
    }
}
#endif
