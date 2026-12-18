#include "live.hpp"
#include "projects.hpp"

#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/flash.h"
#include "command.hpp"

namespace studio {
namespace {
alignas(4) constexpr uint8_t after[] = {
#include "AFTER.inc"
};
constexpr char tide[] = {
#include "SHOW.LUA.inc"
};

static_assert(sizeof(tide) <= sizeof session.script);
unsigned selected, slot;

const band::Transfer* upload;
bool apply() {
    if (!band::load(upload->bytes, upload->size, upload->slot))
        return false;
    auto& image = session.programs[upload->slot - 1];
    image.size = upload->size;
    memcpy(image.data, upload->bytes, image.size);
    return true;
}
bool changeBank() {
    if (slot == 3) {
        if (!resetChord())
            return false;
        session.programs[2].size = 0;
    } else if (slot == 4) {
        clearFx();
        session.programs[3].size = 0;
        if (cfg.desk.buses[0] == 4)
            bus(0, 1, 50);
    } else {
        cfg.bank = selected;
        if (!factory(selected))
            return false;
        for (auto& cc : cfg.cc)
            memset(cc, 0, sizeof cc);
        for (unsigned i = 0; i < 2; i++) {
            cfg.program[i] = 0;
            session.programs[i].size = 0;
        }
    }
    return true;
}
bool reset() {
    memset(&session, 0, sizeof session);
    cfg = Setup{};
    cfg.preset = selected;
    cfg.bank = selected == 1;
    clearFx();
    if (!factory(cfg.bank) || !resetChord())
        return false;
    configure();
    if (selected == 4)
        memcpy(session.script, tide, sizeof tide);
    return true;
}
bool swap(bool (*fn)()) {
    band::stop();
    duet::close();
    if (!pauseEngine(true))
        return false;
    bool ok = runBig(fn);
    if (!pauseEngine(false))
        return false;
    restorePanel();
    return ok;
}
bool scene(unsigned id) {
    selected = id;
    if (!swap(reset))
        return false;
    begin(id, true);
    return id != 4 || script(session.script);
}
bool validScript(const uint8_t* bytes, unsigned n) {
    for (unsigned i = 0; i < n; i++)
        if ((bytes[i] < 32 && bytes[i] != 10 && bytes[i] != 13 && bytes[i] != 9) || bytes[i] > 126)
            return false;
    return true;
}
bool install(band::Transfer& t) {
    if (!t.slot || t.size != t.expected)
        return false;
    upload = &t;
    if (t.slot != 5)
        return swap(apply);
    if (!validScript(t.bytes, t.size))
        return false;
    arm();
    if (scripted()) {
        script(nullptr);
        band::release();
    }
    if (!script(reinterpret_cast<const char*>(t.bytes)))
        return false;
    memcpy(session.script, t.bytes, t.size);
    session.script[t.size] = 0;
    return true;
}
} // namespace
void workspace(void* p) {
    projects::buf = static_cast<uint8_t*>(p) + 256;
}
bool locked() {
    return projects::used || projects::expected;
}
void cancel() {
    projects::used = projects::expected = 0;
}
unsigned bootState() {
    return projects::stored;
}
bool boot() {
    using namespace projects;
    scan();
    if (!stored)
        return true;
    auto* h = bank(newest);
    return recall(h, h->length);
}
bool manage(const char* s, char* reply, unsigned limit, band::Transfer& t, bool streams) {
    unsigned a[2] = {};
    bool ok = false;
    using namespace projects;
    if (!strcmp(s, "cancel") || !strcmp(s, "quiet")) {
        cancel();
        t.slot = 0;
        if (!strcmp(s, "quiet"))
            return false;
        ok = true;
    } else if (!strcmp(s, "snapshot")) {
        cancel();
        t.slot = 0;
        if (snapshot(false)) {
            snprintf(reply, limit, "{\"length\":%u}", used);
            return true;
        }
    } else if (mm::match(s, "fetch", a, 1) && !expected && a[0] < used) {
        static const char digits[] = "0123456789abcdef";
        strcpy(reply, "{\"data\":\"");
        unsigned cursor = strlen(reply);
        for (unsigned j = a[0]; j < used && j < a[0] + 384 && cursor + 5 < limit; j++) {
            reply[cursor++] = digits[buf[j] >> 4];
            reply[cursor++] = digits[buf[j] & 15];
        }
        strcpy(reply + cursor, "\"}");
        return true;
    } else if (mm::match(s, "project", a, 1) && a[0] >= sizeof(Header) && a[0] <= capacity) {
        cancel();
        t.slot = 0;
        band::stop();
        duet::close();
        expected = a[0];
        ok = true;
    } else if (expected && !strncmp(s, "part ", 5)) {
        const char* text = s + 5;
        unsigned n = 0;
        while (*text >= '0' && *text <= '9') {
            n = n * 10 + unsigned(*text++ - '0');
            if (n > capacity)
                return true;
        }
        if (n == used && *text == ' ') {
            unsigned len = strlen(++text);
            if (len && len % 2 == 0 && used + len / 2 <= expected) {
                auto hex = [](char c) {
                    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 16;
                };
                for (unsigned j = 0; j < len; j += 2) {
                    auto x = hex(text[j]), y = hex(text[j + 1]);
                    if (x > 15 || y > 15)
                        return true;
                    buf[used + j / 2] = x * 16 + y;
                }
                used += len / 2;
                ok = true;
            }
        }
    } else if (!strcmp(s, "recall") && expected && used == expected) {
        unsigned n = used;
        cancel();
        ok = recall(reinterpret_cast<const Header*>(buf), n);
    } else if (locked()) {
        return strcmp(s, "status") != 0;
    } else if (!strcmp(s, "boot save") || !strcmp(s, "boot clear")) {
        if (!streams && snapshot(!strcmp(s, "boot clear"))) {
            ok = persist();
            cancel();
        }
    } else if (!strcmp(s, "boot load")) {
        if (stored)
            ok = boot();
    } else if (!strcmp(s, "show 5")) {
        ok = recall(reinterpret_cast<const Header*>(after), sizeof after);
    } else if (mm::match(s, "show", a, 1) && a[0] < 5)
        ok = scene(a[0]);
    else if (mm::match(s, "upload", a, 2))
        ok = t.begin(a[0], a[1]);
    else if (!strncmp(s, "chunk ", 6))
        ok = t.append(s + 6);
    else if (!strcmp(s, "install")) {
        if (t.slot == 5)
            t.bytes[t.size] = 0;
        ok = install(t);
        t.slot = 0;
    } else if (!strcmp(s, "halt") || !strncmp(s, "song ", 5)) {
        if (scripted())
            script(nullptr);
        return false;
    } else if (!strcmp(s, "start") && cfg.preset >= 4 && session.script[0] && !scripted()) {
        arm();
        begin(cfg.preset, false);
        ok = script(session.script);
    } else if (!strcmp(s, "unscript")) {
        script(nullptr);
        session.script[0] = 0;
        band::release();
        ok = true;
    } else if (mm::match(s, "bank", a, 1) && a[0] < 2) {
        selected = a[0];
        slot = 0;
        ok = swap(changeBank);
        if (ok) {
            swapRoutes();
            restorePanel();
        }
    } else if (mm::match(s, "slot", a, 1) && a[0] >= 1 && a[0] <= 4) {
        selected = cfg.bank;
        slot = a[0];
        ok = swap(changeBank);
    } else
        return false;
    strcpy(reply, ok ? "OK" : "ERR");
    return true;
}
} // namespace studio
