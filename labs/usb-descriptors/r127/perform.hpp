#pragma once
// The panel clients and the offline paired rehearsal run this same take loop.
void verifyIdle(Console& cdc) {
    cdc.send("id\n");
    auto id = cdc.wait(750);
#ifdef R143_PANEL
    const auto expected = string("R143 ") + role + " ready=1 busy=0 oe=0 run=";
#else
    const auto expected = string("R127 ") + role + " ready=1 busy=0 run=";
#endif
    if (id.find(expected) != 0)
        throw runtime_error("role, build or idle mismatch");
}
void perform(Console& cdc, Trace& tr, const string& hw) {
    Midi midi(hw);
    unique_ptr<Audio> tx, rx;
    if (tr.take.audio()) {
        tx = make_unique<Audio>(hw, true);
        rx = make_unique<Audio>(hw, false);
        fprintf(stderr, "%c PCM TX period/buffer %lu/%lu RX %lu/%lu\n", role, tx->period, tx->buffer,
                rx->period, rx->buffer);
    }
    auto& t = tr.take;
    guard();
    cdc.send("arm " + to_string(t.run) + " " + to_string(t.duration()) + " " + to_string(mode(t.matrix)) +
             "\n");
    if (cdc.wait(500) != "OK arm")
        throw runtime_error("arm refused");
    fprintf(stderr, "%c armed\n", role);
    puts("ARMED");
    fflush(stdout);
    int64_t tick = 0, deadline = now() + 15500000, start = 0;
    for (;;) {
        guard();
        auto time = now();
        if (time > deadline)
            throw runtime_error("no clock or no completion");
        // Stop renewing before DONE. A last tick can otherwise arrive at an
        // idle board and leave ERR idle ahead of the statistics. Lease is 750 ms.
        if (time >= tick && (!start || time - start < (t.duration() - 150) * 1000LL)) {
            cdc.send("tick\n");
            tick = time + 125000;
        }
        auto s = cdc.line();
        if (s == "GO" && !start) {
            start = now();
            deadline = start + (t.duration() + 1000) * 1000LL;
            if (rx) {
                for (unsigned q = 0; q < tx->buffer / 48 + 1; q++)
                    tx->io(tr, true);
                rx->start();
                tx->start();
            }
        } else if (s == "DONE") {
            if (!start || time - start < (t.duration() - 200) * 1000LL)
                throw runtime_error("early stop");
            midi.drain(&tr);
            break;
        } else if (!s.empty())
            throw runtime_error("unexpected control " + s);
        if (start) {
            auto elapsed = now() - start;
            if (t.cut() && elapsed >= Cut * 1000)
                return; // close while held, no explicit off
            tr.due(elapsed, [&](Msg m) {
                const auto before = now();
                midi.send(m);
                return before;
            });
            midi.drain(&tr);
            if (rx)
                for (int j = 0; j < 4; ++j) {
                    tx->io(tr, true);
                    rx->io(tr, false);
                }
        }
        idle();
    }
    tx.reset();
    rx.reset();
    tr.stats = cdc.stats();
    verifyIdle(cdc);
    fprintf(stderr, "%s", tr.stats.c_str());
}
