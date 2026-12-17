// Included by main.cpp inside its anonymous namespace. The USB task owns this state.
extern "C" int audio_sof();
extern "C" int audio_iso(Byte, Byte, Byte*, unsigned, uint32_t);
Catalog profiles[CFG_TUH_DEVICE_MAX + 1];
struct Session {
    enum Phase { Idle, Clock, Alt, Rate, Drop, Running, DropCapture, DropPlay } phase = Idle;
    Byte addr{};
    Mode *out{}, *in{}, *candidate{};
    bool pending{};
    unsigned consecutive{}, captureErrors{}, badFeedback{}, gap{}, lastPoll{}, frame{};
    player::Audio audio{};
    alignas(4) Byte data[1024]{};
    unsigned serial{};
};
Session session;
unsigned token;
void resetSession() {
    player::stop();
    session = {};
    session.serial = ++token;
}
void activate() {
    auto& s = session;
    s.phase = Session::Running;
    s.lastPoll = time_us_32();
    audio_sof();
    player::stop();
    logf_usb("Audio dev=%u %u Hz OUT=%02x IN=%02x. CC91 mic level starts muted\r\n", s.addr, s.out->rate,
             s.out->ep, s.in ? s.in->ep : 0);
}
void selectMic() {
    auto& s = session;
    s.candidate = profiles[s.addr].pick(s.out);
    if (s.candidate)
        s.phase = s.candidate->protocol ? Session::Clock : Session::Alt;
    else
        activate();
}
void configured() {
    auto& s = session;
    if (s.out) {
        s.in = s.candidate;
        activate();
    } else {
        s.out = s.candidate;
        selectMic();
    }
}
void rejectMode(bool active) {
    auto& s = session;
    s.candidate->failed = true;
    logf_usb("Rejected dev=%u interface=%u alt=%u rate=%u\r\n", s.addr, s.candidate->itf, s.candidate->alt,
             s.candidate->rate);
    if (active)
        s.phase = Session::Drop;
    else if (s.out)
        selectMic();
    else
        resetSession();
}
void controlDone(tuh_xfer_t* x) {
    auto& s = session;
    if (x->user_data != s.serial || s.addr != x->daddr)
        return;
    s.pending = false;
    bool ok = x->result == XFER_RESULT_SUCCESS;
    switch (s.phase) {
    case Session::Clock:
        if (ok && x->actual_len == 4 && s.data[3] == 0 && le24({s.data, 3}) == s.candidate->rate)
            s.phase = Session::Alt;
        else
            rejectMode(false);
        break;
    case Session::Alt:
        if (!ok)
            rejectMode(false);
        else if (s.candidate->programmable)
            s.phase = Session::Rate;
        else
            configured();
        break;
    case Session::Rate:
        if (ok)
            configured();
        else
            rejectMode(true);
        break;
    case Session::Drop:
        rejectMode(false);
        break;
    case Session::DropCapture:
        s.in = nullptr;
        if (s.out->failed)
            s.phase = Session::DropPlay;
        else
            s.phase = Session::Running;
        break;
    case Session::DropPlay:
        resetSession();
        break;
    default:
        break;
    }
}
void setupAudio() {
    auto& s = session;
    if (s.pending || s.phase == Session::Running)
        return;
    if (s.phase == Session::Idle) {
        for (Byte a = 1; a <= CFG_TUH_DEVICE_MAX; ++a) {
            if (!dev[a].mounted || tuh_speed_get(a) != TUSB_SPEED_FULL)
                continue;
            if (auto m = profiles[a].pick()) {
                s.addr = a;
                s.candidate = m;
                s.serial = ++token;
                s.phase = m->protocol ? Session::Clock : Session::Alt;
                break;
            }
        }
        if (!s.addr)
            return;
    }
    auto& m = *s.candidate;
    if (s.phase == Session::Rate || s.phase == Session::Clock) {
        bool get = s.phase == Session::Clock;
        auto& cat = profiles[s.addr];
        tusb_control_request_t req{};
        req.bmRequestType = get ? 0xa1 : 0x22;
        req.bRequest = 1;
        req.wValue = 0x100;
        req.wIndex = get ? (unsigned(cat.clock) << 8) | cat.control : m.ep;
        req.wLength = get ? 4 : 3;
        for (int i = 0; i < 4; i++)
            s.data[i] = Byte(m.rate >> (8 * i));
        tuh_xfer_t x{};
        x.daddr = s.addr;
        x.setup = &req;
        x.buffer = s.data;
        x.complete_cb = controlDone;
        x.user_data = s.serial;
        s.pending = tuh_control_xfer(&x);
    } else {
        auto target = s.phase == Session::DropPlay ? s.out : s.phase == Session::DropCapture ? s.in : &m;
        s.pending = tuh_interface_set(s.addr, target->itf, s.phase == Session::Alt ? m.alt : 0, controlDone,
                                      s.serial);
    }
}
void audioFrame() {
    auto& s = session;
    if (s.phase != Session::Running)
        return;
    auto now = time_us_32(), elapsed = now - s.lastPoll;
    s.lastPoll = now;
    int sof = audio_sof();
    if (sof < 0)
        return;
    if (elapsed > 110) {
        ++s.gap;
        return;
    } // a long control transfer or enumeration, wait for a fresh SOF
    if (mm::Ring<engine::Frame>::read(player::ready) != player::generation)
        return;
    auto& m = *s.out;
    if (!s.frame) {
        player::output.discard();
        s.frame = 1;
        return;
    }
    if (s.frame == 1 && player::output.size() < 192)
        return;
    ++s.frame;
    if (s.frame == 160)
        player::send({9, 144, 64, 52});
    if (s.frame == 320) {
        player::send({8, 128, 64, 0});
        player::send({9, 144, 71, 48});
    }
    if (s.frame == 490)
        player::send({8, 128, 71, 0});
    auto deadline = now + 840;
    auto n = s.audio.playback(m, s.data);
    int sent = n ? audio_iso(s.addr, m.ep, s.data, n, deadline) : -1;
    if (sent < 0) {
        if (sent == -2) {
            ++s.gap;
            if (++s.consecutive >= 100)
                m.failed = true;
        } else if (++s.consecutive >= 12)
            m.failed = true;
    } else {
        ++s.audio.packets;
        s.consecutive = 0;
        if (m.async && !(s.frame % (1u << m.refresh))) {
            int got = audio_iso(s.addr, m.feedback, s.data, m.feedbackSize, deadline);
            if (got > 0 && s.audio.clock.adjust(m, {s.data, unsigned(got)}))
                s.badFeedback = 0;
            else if (++s.badFeedback >= 24)
                m.failed = true;
        }
        if (s.in) {
            int got = audio_iso(s.addr, s.in->ep, s.data, s.in->maxBytes, deadline);
            if (got >= 0) {
                s.audio.capture(*s.in, {s.data, unsigned(got)});
                s.captureErrors = 0;
            } else if (++s.captureErrors >= 24) {
                logf_usb("Mic disabled after transfer errors\r\n");
                s.phase = Session::DropCapture;
            }
        }
    }
    if (m.failed) {
        logf_usb("Audio transfer failed, retrying smaller modes\r\n");
        s.phase = s.in ? Session::DropCapture : Session::DropPlay;
    }
}
