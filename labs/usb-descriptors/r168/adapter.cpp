// Browser storage adapter for R164. Preserve the active and parent takes while
// writing the next immutable ID. Project source pages stay in the input bank.
#include "player.hpp"
#include <cstring>
using namespace mm164;
namespace {
Byte tapeRAM[3][100][2048];
unsigned nextID = 1;
bool getPage(void*, uint32_t id, uint32_t page, Byte* data) {
    if (!id || page >= 100)
        return false;
    memcpy(data, tapeRAM[id % 3][page], 2048);
    return true;
}
bool putPage(void*, uint32_t id, uint32_t page, const Byte* data) {
    if (!id || page >= 100)
        return false;
    memcpy(tapeRAM[id % 3][page], data, 2048);
    return true;
}
Host studioHost() {
    return {
        nullptr, nullptr, nullptr, {nullptr, 100, getPage, putPage, [](void*, uint32_t) { return true; }}};
}
} // namespace
// Generated from the pinned browser ABI with its constructor passed studioHost().
#include "studio-bridge.inc"

extern "C" {
unsigned inspect(unsigned field, unsigned i) {
    auto& p = *livePlayer();
    auto& cfg = p.graph.patch();
    auto& profile = p.piano.profile();
    switch (field) {
    case 0:
        return p.project.version();
    case 1:
        return p.settings.streams;
    case 2:
        return p.tape.active() | p.tape.pending() << 1 | (p.tape.previous() != 0) << 2;
    case 3:
        return p.song.transport().recorder + 1;
    case 4:
        return p.song.rows();
    case 5:
        return i < 2 ? (i ? p.b : p.a).panel.page : 0;
    case 6:
        return i < 2 ? (i ? p.b : p.a).panel.visibleBeat() : 0;
    case 7:
        return i < 2 ? p.selection(i) : 0;
    case 8:
        return profile.first | profile.count << 8 | profile.pedals << 16 | profile.scene.split << 24;
    case 9: {
        if (i >= 128)
            return 0;
        auto key = p.piano.key(i);
        return key.rgb | key.held << 24 | key.sustained << 25 | key.selected << 26 | key.recording << 27 |
               key.touched << 28;
    }
    case 10:
        return p.graph.held();
    case 11:
        return i < cfg.routes ? cfg.audio[i].gain : 0;
    case 12:
        return cfg.routes;
    case 13:
        return p.tape.previous();
    case 14:
        return p.tape.cursor();
    case 15:
        return p.tape.frames();
    case 16:
        return i < 2 ? (i ? p.b : p.a).panel.t : 0;
    case 17:
        return sizeof(Player);
    case 22:
        return i < 2 ? (i ? p.b : p.a).panel.bank : 0;
    case 23:
        return i < 2 ? reinterpret_cast<uintptr_t>((i ? p.b : p.a).panel.msg) : 0;
    case 18:
        return p.graph.view(Main).ticket.generation;
    }
    if (i >= 16)
        return 0;
    auto& slot = p.settings.slot[i];
    if (field == 19) {
        for (unsigned j = 0; j < unsigned(Sound::Count); j++) {
            auto s = mm159::stock(Sound(j));
            if (!memcmp(&slot.patch.voice, &s->voice, sizeof s->voice) &&
                !memcmp(slot.patch.insert, s->insert, sizeof s->insert))
                return j;
        }
        return 7;
    }
    if (field == 20)
        return slot.minimum | slot.limit << 8;
    if (field == 21) {
        auto index = cfg.find(Keys);
        return index < cfg.count ? cfg.port[index].in.cables[i] : 0;
    }
    return 0;
}
int edit(unsigned op, unsigned i, unsigned j, unsigned k, unsigned l) {
    auto& p = *livePlayer();
    p.clearError();
    reason = "";
    auto& t = p.tape;
    using T = mm160::Status;
    auto tape = [&](T rc) {
        if (rc == T::ok)
            return 1;
        reason = mm160::reason(rc);
        return 0;
    };
    if (op == 0) {
        nextID = std::max(t.take(), t.previous()) + 1;
        return 1;
    }
    if (op == 1 || op == 2) {
        if (p.graph.muted() || t.pending() || !nextID)
            return 0;
        // Never overwrite either active page bank, including after an undo.
        while (nextID &&
               ((t.take() && t.take() % 3 == nextID % 3) || (t.previous() && t.previous() % 3 == nextID % 3)))
            ++nextID;
        if (!nextID)
            return 0;
        if (op == 2) {
            t.stop();
            if (!tape(t.play()))
                return 0;
        }
        auto rc = op == 1 ? t.record(nextID, 48000) : t.overdub(nextID);
        if (rc == T::ok)
            ++nextID;
        return tape(rc);
    }
    if (op == 3) {
        if (t.pending())
            return 0;
        t.stop();
        return tape(t.undo());
    }
    if (op == 4 && i < 8) {
        if (!p.song.transport().playing)
            p.song.play();
        return bool(p.song.overdub(i));
    }
    if (op == 5) {
        p.song.endTake();
        return 1;
    }
    if (op == 6 && i >= 1 && i <= 16 && j <= 6 && k <= 6) {
        auto rc = p.configure(i, j, k);
        reason = p.error;
        return rc == Status::ok;
    }
    if (op == 7 || op == 8) {
        auto q = p.graph.patch();
        if (op == 7) {
            auto index = q.find(Keys);
            if (i >= 16 || j > 65535 || index >= q.count)
                return 0;
            q.port[index].in.cables[i] = j;
        } else {
            if (i >= q.routes || j > 256)
                return 0;
            q.audio[i].gain = j;
        }
        auto rc = p.graph.apply(q);
        if (rc != Code::Ok)
            reason = r158::reason(rc);
        return rc == Code::Ok;
    }
    if (op == 9 && i <= 127 && j >= 25 && j <= 88 && i + j <= 128 && k <= 3 && l && l < 128) {
        auto profile = p.piano.profile();
        profile.first = i;
        profile.count = j;
        profile.pedals = k;
        profile.scene.split = l;
        return p.piano.attach(p.frame(), profile);
    }

    return 0;
}
}
