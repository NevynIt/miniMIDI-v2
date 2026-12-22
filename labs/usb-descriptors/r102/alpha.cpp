// Temporary RP2350B SRAM probe. Native CDC, PIO host and P2 UART only.
#include "board.hpp"
#include "marks.hpp"
#include "hardware/pio.h"
#include "hardware/dma.h"
#include "hardware/sync.h"
#include "host/hcd.h"
#include "cdc.hpp"
#include "../r96/midi.hpp"
using namespace duet;
extern "C" endpoint_t pio_usb_ep_pool[PIO_USB_EP_POOL_CNT];

struct Bus : MidiBus {
    bool device() { return tud_inited(); }
    void serviceDevice() { tud_task_ext(0, false); }
    bool pio() {
        if (clock_get_hz(clk_sys) != 120000000 || dma_channel_is_claimed(7) || outputs(10) || outputs(18))
            return false;
        for (unsigned i = 0; i < 3; ++i)
            if (pio_sm_is_claimed(pio0, i))
                return false;
        pio_usb_configuration_t cfg = PIO_USB_DEFAULT_CONFIG;
        cfg.pin_dp = 16;
        cfg.tx_ch = 7;
        tusb_rhport_init_t root{TUSB_ROLE_HOST, TUSB_SPEED_FULL};
        return tuh_configure(1, TUH_CFGID_RPI_PIO_USB_CONFIGURATION, &cfg) && tusb_init(1, &root);
    }
};
static Bus bus;
static Host<Bus> host(bus);
static Lamps screen;
static constexpr Origin sim = Origin::Sim;
static unsigned start, configs, mounts, joins, lost, arrival, depart, rxCables, txCables;
static unsigned pauseUntil, busyUs, nextPaint, phase;
static unsigned lastSeen, retire, retiredKeys, retiredPads, retiredPedal;
static bool paused, painting;
static Keys keys;

struct Device {
    unsigned dev, hub, port, speed, vid, pid, len, at, up;
    char text[324];
    bool scan(unsigned a, const uint8_t *d, unsigned n) {
        Port info;
        if (!info.describe(d, n))
            return false;
        dev = a;
        len = n;
        at = time_us_32() - start;
        tuh_bus_info_t path{};
        if (!tuh_bus_info_get(a, &path))
            return false;
        hub = path.hub_addr;
        port = path.hub_port;
        speed = path.speed;
        unsigned written = 0;
        while (n) {
            char tmp[42] = "";
            if (d[1] == 4 && d[0] >= 9)
                snprintf(tmp, sizeof tmp, " i%u.%u=%02x/%02x/%02x", d[2], d[3], d[5], d[6], d[7]);
            if (d[1] == 5 && d[0] >= 7)
                snprintf(tmp, sizeof tmp, " e%02x=%u/%u/%u", d[2], d[3] & 3, d[4] + 256 * d[5], d[6]);
            if (written + strlen(tmp) >= sizeof text)
                return false;
            strcpy(text + written, tmp);
            written += strlen(tmp);
            n -= *d;
            d += *d;
        }
        return true;
    }
};
static Device topology[1 + CFG_TUH_DEVICE_MAX + CFG_TUH_HUB];
struct Irq {
    unsigned n, total, max, late, last, gap, done, fail;
};
static volatile Irq irq{};
static volatile unsigned simAddress;
extern "C" void r102_frame_done(uint32_t now, uint32_t cost) {
    ++irq.n;
    irq.total += cost;
    if (cost > irq.max)
        irq.max = cost;
    if (cost >= 1000)
        ++irq.late;
    if (irq.last && now - irq.last > irq.gap)
        irq.gap = now - irq.last;
    irq.last = now;
}
extern "C" void __real_hcd_event_handler(const hcd_event_t *, bool);
extern "C" void __wrap_hcd_event_handler(const hcd_event_t *ev, bool isr) {
    if (ev->event_id == HCD_EVENT_XFER_COMPLETE) {
        if (ev->xfer_complete.result == XFER_RESULT_SUCCESS) {
            ++irq.done;
            if (simAddress && ev->dev_addr == simAddress && ev->xfer_complete.ep_addr == 0x81)
                marks.add(ev->xfer_complete.len, time_us_32());
        } else
            ++irq.fail;
    }
    __real_hcd_event_handler(ev, isr);
}
extern "C" void tuh_enum_descriptor_device_cb(uint8_t a, const tusb_desc_device_t *d) {
    if (a >= std::size(topology))
        return;
    auto &t = topology[a];
    t = {};
    t.vid = d->idVendor;
    t.pid = d->idProduct;
}
extern "C" bool tuh_enum_descriptor_configuration_cb(uint8_t a, uint8_t, const tusb_desc_configuration_t *d) {
    ++configs;
    return a < std::size(topology) && d->wTotalLength <= CFG_TUH_ENUMERATION_BUFSIZE &&
           topology[a].scan(a, reinterpret_cast<const uint8_t *>(d), d->wTotalLength);
}
extern "C" void tuh_mount_cb(uint8_t a) {
    if (a < std::size(topology))
        topology[a].up = time_us_32() - start;
    ++mounts;
}
extern "C" void tuh_umount_cb(uint8_t a) {
    if (a < std::size(topology))
        topology[a] = {};
}
extern "C" void tuh_midi_mount_cb(uint8_t idx, const tuh_midi_mount_cb_t *it) {
    uint16_t vid, pid;
    if (!tuh_vid_pid_get(it->daddr, &vid, &pid))
        return;
    const auto id = host.mount(idx, vid, pid, it->rx_cable_count, it->tx_cable_count);
    if (id && id == host.session(sim)) {
        simAddress = it->daddr;
        ++joins;
        arrival = time_us_32() - start;
        rxCables = it->rx_cable_count;
        txCables = it->tx_cable_count;
    }
}
extern "C" void tuh_midi_umount_cb(uint8_t idx) {
    const auto id = host.token(idx);
    if (id && id == host.session(sim)) {
        simAddress = 0;
        ++lost;
        depart = time_us_32() - start;
        paused = false;
        busyUs = 0;
    }
    host.detach(id);
}
extern "C" void tuh_midi_rx_cb(uint8_t idx, uint32_t) {
    Packet p;
    while (tuh_midi_packet_read(idx, p.data()))
        host.receive(host.token(idx), p, time_us_32());
}
extern "C" void tuh_midi_tx_cb(uint8_t idx, uint32_t n) {
    host.complete(idx, n);
}

struct Window {
    unsigned n{}, digest = fnv, ack{}, miss{}, pictures{}, hashLights = fnv;
    unsigned arrived[limit]{}, us[limit]{};
    unsigned started{}, maxPoll{}, lastPoll{}, spins{}, maxCost{}, tick{}, missed{}, peakDelay{}, other{};
};
static Window w;
static unsigned baseTx, baseDone, baseDrop, baseBusy, baseStale, baseRejected, baseRx[2];
static void resetWindow() {
    w = {};
    keys = {};
    marks.clear();
    const auto &c = host.count[slot(sim)];
    baseTx = c.tx;
    baseDone = c.completed;
    baseDrop = c.drops;
    baseBusy = c.busy;
    baseStale = host.stale.load();
    baseRejected = host.rejected;
    baseRx[0] = c.rx[0];
    baseRx[1] = c.rx[1];
    unsigned s = save_and_disable_interrupts();
    irq.n = irq.total = irq.max = irq.late = irq.last = irq.gap = irq.done = irq.fail = 0;
    w.started = time_us_32();
    w.tick = w.started + 1000;
    restore_interrupts(s);
}
static void drain() {
    host.drain(
        [](Origin o, unsigned) {
            if (o != sim)
                return;
            ++retire;
            retiredKeys = keys.held;
            retiredPads = keys.pad;
            retiredPedal = keys.pedal;
            keys.release();
        },
        [](const Event &e) {
            if (e.origin != sim) {
                ++w.other;
                return;
            }
            const Packet p = {Byte((e.cable << 4) | (e.status >> 4)), e.status, e.data1, e.data2};
            const unsigned delay = time_us_32() - e.us;
            if (w.n < limit) {
                w.arrived[w.n] = e.us;
                w.us[w.n] = delay;
            }
            if (delay > w.peakDelay)
                w.peakDelay = delay;
            keys.apply(p);
            w.digest = hash(w.digest, p);
            if (host.sendLamp(e.session, response(w.n, p)))
                ++w.ack;
            else
                ++w.miss;
            ++w.n;
        });
}
// Once per ms. Every repaint sends the same 55 Note On lamp addresses as
// Live. A phase change changes every lamp. Never let a drawing span sessions.
static void paint(unsigned now) {
    const auto token = host.session(sim);
    if (token != lastSeen) {
        lastSeen = token;
        painting = attached(token);
        phase = 0;
        nextPaint = now + busyUs;
    }
    if (!host.online(sim))
        return;
    if (!painting && busyUs && int32_t(now - nextPaint) >= 0) {
        phase ^= 1;
        nextPaint = now + busyUs;
        painting = true;
    }
    if (!painting)
        return;
    screen.paint(host, sim, [](unsigned i) { return light(i, phase); });
    if (screen.sent[54] == light(54, phase)) {
        screen.next = 0;
        painting = false;
        ++w.pictures;
        for (auto &lamp : screen.sent)
            w.hashLights = hash(w.hashLights, lamp);
    }
}
static void command(const char *s) {
    unsigned n;
    if (!strcmp(s, "id")) {
        say("LINK 1.0 chip=RP2350B uid=%s via=%s tx=32 rx=33 ms=%u build=R102A rev=2 audio_oe=%u sd_oe=%u "
            "host=%u",
            uid, usb ? "usb" : "uart", unsigned(to_ms_since_boot(get_absolute_time())), outputs(18),
            outputs(10), host.hosting());
    } else if (!strcmp(s, "BOOTSEL") || !strcmp(s, "bootsel"))
        reset_usb_boot(0, 0);
    else if (!strcmp(s, "start") && !start && !outputs(10) && !outputs(18)) {
        start = time_us_32();
        host.begin(true);
        resetWindow();
        say("OK host=%u", host.hosting());
    } else if (!strcmp(s, "tree")) {
        unsigned ep = 0;
        for (auto &e : pio_usb_ep_pool)
            ep += e.size != 0;
        say("TREE us=%lu configs=%u mounts=%u joins=%u lost=%u sim=%lu apc=%lu guest=%lu cables=%u/%u "
            "arrival=%u depart=%u used=%u/%u sm=%u%u%u%u dma7=%u sd_oe=%u audio_oe=%u",
            time_us_32() - start, configs, mounts, joins, lost, host.session(sim), host.session(Origin::Apc),
            host.session(Origin::Guest), rxCables, txCables, arrival, depart, ep,
            unsigned(PIO_USB_EP_POOL_CNT), pio_sm_is_claimed(pio0, 0), pio_sm_is_claimed(pio0, 1),
            pio_sm_is_claimed(pio0, 2), pio_sm_is_claimed(pio0, 3), dma_channel_is_claimed(7), outputs(10),
            outputs(18));
    } else if (numbers(s, "node", n) && n < std::size(topology)) {
        const auto &d = topology[n];
        if (!d.dev)
            return say("EMPTY");
        say("NODE a=%u hub=%u port=%u speed=%u vid=%04x pid=%04x len=%u at=%u mount=%u%s", d.dev, d.hub,
            d.port, d.speed, d.vid, d.pid, d.len, d.at, d.up, d.text);
    } else if (!strcmp(s, "pool")) {
        char buf[416]{};
        unsigned k = 0;
        for (auto &e : pio_usb_ep_pool)
            if (e.size && k + 18 < sizeof buf)
                k += snprintf(buf + k, sizeof(buf) - k, " %u:%02x/%u", e.dev_addr, e.ep_num, e.size);
        say("POOL%s", buf);
    } else if (!strcmp(s, "stat")) {
        const auto &c = host.count[slot(sim)];
        say("A session=%lu keys=%lu panel=%lu rx=%u hash=%08x ack=%u miss=%u tx=%lu done=%lu pictures=%u "
            "lamps=%08x busy=%lu drops=%lu stale=%lu rejected=%lu other=%u paused=%u paint=%u audio_oe=%u "
            "sd_oe=%u completed=%u badmark=%u",
            host.session(sim), c.rx[0] - baseRx[0], c.rx[1] - baseRx[1], w.n, w.digest, w.ack, w.miss,
            c.tx - baseTx, c.completed - baseDone, w.pictures, w.hashLights, c.busy - baseBusy,
            c.drops - baseDrop, host.stale.load() - baseStale, host.rejected - baseRejected, w.other, paused,
            painting, outputs(18), outputs(10), unsigned(marks.length), unsigned(marks.bad));
    } else if (!strcmp(s, "keys")) {
        say("KEY held=%u down=%u pedal=%u pad=%u hits=%u/%u/%u/%u knobs=%u unknown=%u retire=%u "
            "cleared=%u/%u/%u",
            keys.held, keys.down, keys.pedal, keys.pad, keys.struck[0], keys.struck[1], keys.struck[2],
            keys.struck[3], keys.knobs, keys.unknown, retire, retiredKeys, retiredPedal, retiredPads);
    } else if (!strcmp(s, "load")) {
        unsigned flags = save_and_disable_interrupts();
        unsigned elapsed = time_us_32() - w.started, frames = irq.n, total = irq.total, peak = irq.max,
                 late = irq.late, gap = irq.gap, ok = irq.done, fail = irq.fail;
        restore_interrupts(flags);
        say("LOAD us=%u frames=%u irq=%u max=%u over=%u gap=%u good=%u fail=%u calls=%u poll=%u service=%u "
            "missed=%u delay=%u",
            elapsed, frames, total, peak, late, gap, ok, fail, w.spins, w.maxCost, w.maxPoll, w.missed,
            w.peakDelay);
    } else if (numbers(s, "times", n) && n < w.n && n < limit) {
        char buf[352];
        int k = 0;
        for (unsigned j = n; j < n + 8 && j < w.n && j < limit; ++j)
            k += snprintf(buf + k, sizeof(buf) - k, " %u,%u,%u", w.arrived[j], w.us[j],
                          j < marks.length ? w.arrived[j] - marks.when[j] : 0);
        say("T%s", buf);
    } else if (!strcmp(s, "clear") && !paused && !painting && !busyUs && !keys.held && !keys.pad &&
               !keys.pedal) {
        resetWindow();
        say("OK cleared");
    } else if (numbers(s, "paint", n) && (!n || (n >= 7 && n <= 1000))) {
        busyUs = n * 1000;
        nextPaint = time_us_32();
        say("OK paint");
    } else if (!strcmp(s, "stall")) {
        paused = true;
        pauseUntil = time_us_32() + 3000000;
        say("OK stalled");
    } else if (!strcmp(s, "resume")) {
        paused = false;
        say("OK resume");
    } else
        say("ERR");
}
int main() {
    static_assert(!PICO_RP2350A && PICO_NO_FLASH);
    if (watchdog_enable_caused_reboot())
        reset_usb_boot(0, 0);
    set_sys_clock_khz(120000, true);
    setup(32, alphaID);
    tusb_rhport_init_t dev{TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
    if (!tusb_init(0, &dev))
        reboot();
    const unsigned boot = time_us_32();
    for (;;) {
        if (!start)
            tud_task_ext(0, false);
        else {
            unsigned before = time_us_32();
            if (w.lastPoll && before - w.lastPoll > w.maxPoll)
                w.maxPoll = before - w.lastPoll;
            w.lastPoll = before;
            ++w.spins;
            host.poll();
            unsigned now = time_us_32();
            if (now - before > w.maxCost)
                w.maxCost = now - before;
            if (paused && int32_t(now - pauseUntil) >= 0)
                paused = false;
            if (!paused)
                drain();
            if (int32_t(now - w.tick) >= 0) {
                unsigned skip = (now - w.tick) / 1000;
                w.missed += skip;
                w.tick += 1000 * (skip + 1);
                paint(now);
            }
        }
        console();
        if (time_us_32() - boot > 240000000 || outputs(18) || outputs(10))
            reboot();
        watchdog_update();
    }
}
