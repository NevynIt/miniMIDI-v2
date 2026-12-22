// Included from cases.cpp, so the very same held phrase exercises the stall.
void stalled(unsigned offset) {
    auto &r = fresh(true);
    chord(r);
    int16_t mono[48];
    auto fold = r97::fold48(r.pcm, mono, 32767);
    assert(fold.peak && !fold.limited);
    assert(r.sink.push48(mono));
    r.sink.complete(); // complete the initial prime, first signal bank now owned
    assert(r.sink.push48(mono));
    assert(!r.sink.ready() && r.port.primes == 1);
    r.port.cursor = offset;
    r.port.blocked = true;
    const auto *owned = r.port.bank;
    u32 frozen[48];
    memcpy(frozen, owned, sizeof frozen);

    // Mirror R101's six tagged PCM blocks at the digital output boundary.
    struct Frame { u32 epoch; Stereo samples; } buffered[6];
    for (auto &frame : buffered) {
        frame.epoch = r.sink.stamp().epoch;
        memcpy(frame.samples, r.pcm, sizeof r.pcm);
    }
    for (int j = 0; j < 64; ++j)
        assert(r.m.enqueue(j % 2, {0, 144, 50, 82}));
    assert(r.mount(Origin::Sim) && r.mount(Origin::Replay));
    for (auto o : {A, G, P, Origin::Sim, Origin::Replay}) {
        int quota = o == G || o == Origin::Replay ? 16 : 32;
        if (o == P) { // correctly stamped, but the wrong side of Panic
            r.midi(P, 1, 144, 91, 127);
            r.midi(P, 1, 128, 91);
            quota -= 2;
        }
        for (int n = 0; n < quota; ++n)
            r.key(o, 48 + n, 127);
    }
    assert(r.p.shift && r.m.queued == 64 && r.m.seq.scheduled() && r.m.seq.pending());
    auto before = r.host.session(A);
    assert(!r.offer(before, 1, 144, 81, 127)); // Shift + Stop, no FIFO space
    assert(r.port.clamps >= 1 && !r.port.output() && r.port.muted && !r.sink.armed());
    assert(!r.sink.push48(mono) && r.sink.stamp().epoch == 1);
    assert(r.x.service());
    assert(!r.m.seq.scheduled() && !r.m.seq.voices() && !r.m.queued && r.m.panic);
    assert(r.port.aborts == 1 && r.sink.stats().discarded == 2);
    for (auto &frame : buffered) {
        assert(any(frame.samples) && frame.epoch == 0);
        if (frame.epoch != r.sink.stamp().epoch)
            memset(frame.samples, 0, sizeof frame.samples);
        assert(!any(frame.samples));
    }
    for (int j = 0; j < 1000; ++j) {
        assert(!r.x.service() && !r.sink.arm({1, true}) && !r.port.output());
        r.sink.complete(); // simulated stale completion
    }
    assert(owned == r.port.bank && !memcmp(frozen, owned, sizeof frozen));
    r.run();
    r.run();
    assert(r.quiet() && r.m.panic && r.host.stale.load() == 32 && r.x.rejected == 96);
    assert(r.host.count[0].drops == 1 && !r.port.resets);
    r.press(81, false);
    r.press(98, false);
    r.tap(93); // Record cannot unmute
    r.page(live::Play);
    r.key(A, 64, 127);
    r.run();
    assert(r.quiet() && r.m.panic && !r.x.start(1));
    r.press(91, true); // Pressed while abort has yet to complete
    r.run();
    assert(r.m.panic && !r.sink.armed() && r.quiet());
    r.port.blocked = false;
    r.press(91, true); // repeated down is not a new gesture
    r.tap(93);
    r.run();
    assert(r.port.resets == 1 && r.port.muted && !r.sink.armed() && r.m.panic && !any(r.pcm));
    assert(!r.m.recording && !r.m.seq.transport().playing && !r.sink.arm({0, true}));
    for (unsigned j = 0; j < 48; ++j)
        assert(owned[j] == 0);
    r.press(91, false);
    r.tap(91);
    r.run();
    assert(!r.m.panic && r.sink.armed() && r.m.seq.transport().playing && any(r.pcm));
    assert(!r.m.recording && !r.gates(14, 64) && r.port.primes == 2);
    for (unsigned j = 0; j < 48; ++j)
        assert(!r.port.bank[j]);
    assert(r97::fold48(r.pcm, mono, 32767).peak && r.sink.push48(mono));
    r.sink.complete();
    assert(r.sink.stats().signal == 2);
}

void gestures() {
    // PC supplies the keys, APC supplies the edit page. Disconnect only APC.
    auto &r = fresh();
    r.page(live::Steps);
    r.midi(P, 2, 144, 65, 87);
    r.run();
    assert(r.p.heldCount == 1 && r.p.keyOwner[65] && r.gates(14, 65));
    r.detach(A);
    r.run();
    assert(r.p.heldCount == 1 && r.p.heldKeys[0].key == 65 && r.gates(14, 65));
    r.detach(P);
    r.run();
    assert(!r.p.keyOwner[65] && !r.p.heldCount && !r.gates(14, 65));

    // First retire a rendered pad and a preview. Both have independent voices.
    auto &s = fresh();
    s.page(live::Play);
    s.press(live::coord(0), true);
    s.press(live::coord(16), true);
    s.drain();
    s.m.preview(2, {67, 94});
    s.render();
    assert(s.p.layerPad == 0 && s.p.audition[16] && s.gates(20, 67));
#ifdef APC_LIVE_SAMPLES
    assert(s.samples(3, s.host.session(A)) && s.samples(20, s.host.session(A)));
#endif
    s.detach(A);
    s.run();
    assert(s.p.layerPad < 0 && !s.p.audition[16] && !s.gates(20, 67));
#ifdef APC_LIVE_SAMPLES
    assert(!s.m.attacks.active());
#endif
    // Interleave Live's own queue after host dispatch but before rendering.
    // Preview and real clip use the same physical patchbay port here.
    auto &q = fresh(true);
    q.page(live::Device);
    q.key(A, 70, 120);
    q.key(G, 65, 96);
    q.key(P, 69, 92);
    q.drain();
    q.m.preview(2, {61, 110});
    assert(q.m.enqueue(6, {0, 144, 62, 92}));
    while (q.m.queued < 64)
        assert(q.m.enqueue(14, {0, 144, 44, 88}));
    q.detach(A);
    q.drain();
    assert(q.m.queued == 3 && q.m.queue[0].event.a == 65 && q.m.queue[1].event.a == 69 &&
           q.m.queue[2].event.a == 62 && !q.p.keyOwner[70]);
    q.render();
    assert(q.gates(6, 62) && q.gates(1, 65) && q.gates(2, 69) && !q.gates(14) && !q.gates(20));
    q.midi(G, 0, 176, 123, 0);
    q.run();
    assert(!q.gates(1) && q.gates(2, 69) && q.gates(6, 62) && !q.m.drops);
    // FIFO backpressure protects Live's own 64-entry batch during 9-way pedal fan-out.
    auto &b = fresh();
    b.tap(91);
    b.run();
    for (int i = 0; i < 32; ++i)
        b.pedal(A, !(i & 1));
    for (int j = 0; j < 16; ++j) {
        b.drain();
        assert(b.m.queued == 18);
        b.render();
        assert(!b.m.drops && b.gates(6, 62) && !b.m.pedal[14]);
    }
}
