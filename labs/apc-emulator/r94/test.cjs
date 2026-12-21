"use strict";
const fs = require("node:fs");
const check = require("node:assert/strict");
const { spawnSync } = require("node:child_process");
const { crc32 } = require("node:zlib");
const openReed = require("../web/r94/session.js");
const ref = require("../build/r94/reference.json");
const stop = () => {
  try {
    fs.lstatSync("/tmp/minimidi-watch-20261219/STOP");
    process.exit(97);
  } catch (e) {
    if (e.code !== "ENOENT") throw e;
  }
};
const save = (name, body) => {
  const text = JSON.stringify(body, null, 2) + "\n";
  if (process.argv.includes("--write")) fs.writeFileSync(name, text);
  else check.equal(fs.readFileSync(name, "utf8"), text, name);
};
const crc = (data) => crc32(data).toString(16).padStart(8, "0");
const A = 0,
  P = 1,
  W = 2;
const key = (who, n = 71, on = true) => [who, 0, on ? 144 : 128, n, on ? 91 : 0];
const sustain = (who, on = true) => [who, 0, 176, 64, on ? 127 : 0];
const left = (on = true) => [P, 0, 176, 67, on ? 127 : 0];
const tap = (who, n) => [key(who, n), key(who, n, false)];
const pad = (n) => [
  [A, 1, 144, n, 127],
  [A, 1, 128, n, 0],
];
const choose = [
  [A, 1, 144, 98, 127],
  [A, 1, 144, 86, 127],
  [A, 1, 128, 98, 0],
  [A, 1, 128, 86, 0],
];
const walk = [
  [
    "APC catches B4",
    "Press B4, lower Sustain, then release the key. Open Presets in the browser. The APC stays on Voice.",
    [key(A), sustain(A), key(A, 71, false), [W, 4, 1]],
    1,
    1,
  ],
  [
    "Two players, one B4",
    "On the P-85 hold the left pedal and tap B0 for Upper. Play B4 in the middle zone. Both players now own a single gate.",
    [left(), ...tap(P, 23), key(P), sustain(P)],
    1,
    3,
  ],
  [
    "One preset reaches everyone",
    "Tap D1 on the P-85 to recall Brass. Drive, Tone and Level change together. The focus on each surface stays put.",
    tap(P, 26),
    2,
    3,
  ],
  [
    "The browser falls behind",
    "Pause incoming browser feedback. Turn K2 up one tick on the APC. The piano sees Tone 105, the browser still shows 104.",
    [
      [W, 6, 1],
      [A, 1, 176, 49, 1],
    ],
    3,
    3,
  ],
  [
    "An old edit loses",
    "Try Felt from that older browser view. The owner rejects it and replies with the current values. B4 keeps ringing.",
    [[W, 3, 0]],
    3,
    3,
  ],
  [
    "Old feedback arrives",
    "Deliver the old snapshot. It cannot rewind the browser. Resume updates, open Controls and focus Level.",
    [
      [W, 7],
      [W, 6, 0],
      [W, 4, 0],
      [W, 5, 2],
    ],
    3,
    3,
  ],
  [
    "The browser changes Level",
    "Set Level to 81. The three displays agree again. The APC still targets Tone and the piano still targets Upper.",
    [[W, 2, 2, 81]],
    4,
    3,
  ],
  [
    "Open the APC chooser",
    "Send Shift + Select on cable 1. The sustained key on cable 0 and the piano stay live.",
    choose,
    4,
    3,
  ],
  [
    "Only the APC changes page",
    "Tap the second lit pad. Presets opens on the APC while the piano stays in Edit and the browser stays on Controls.",
    pad(25),
    4,
    3,
  ],
  [
    "Two independent pedals",
    "Lift the left pedal, then release B4 on the P-85. The right pedal holds its share of B4. Both keybeds are now hands free.",
    [left(false), key(P, 71, false)],
    4,
    3,
  ],
  [
    "Unplug the APC",
    "Disconnect its two simulated cables together. Only the P-85 pedal now owns B4.",
    [[A, 8, 0]],
    4,
    2,
  ],
  [
    "Edit while disconnected",
    "Change Drive to 92 from the browser. The piano sees the change immediately. The APC is offline.",
    [
      [W, 5, 0],
      [W, 2, 0, 92],
    ],
    5,
    2,
  ],
  [
    "Reconnect without replaying keys",
    "Reconnect the APC. It keeps its page and gets the latest values. A snapshot from its old session is discarded.",
    [
      [A, 8, 1],
      [A, 7],
    ],
    5,
    2,
  ],
  [
    "Last pedal up",
    "Lift the P-85 sustain pedal. The one B4 gate closes on the final release. All three views agree on the same instrument.",
    [sustain(P, false)],
    5,
    0,
  ],
];
(async () => {
  stop();
  const u = await openReed(fs.readFileSync("web/r94/engine.wasm"));
  const trace = [],
    expected = [],
    audio = [];
  const state = u.state;
  function snap(command, result = 0) {
    const lamps = Array.from({ length: 43 }, (_, i) => u.led(i < 40 ? i : i + 24));
    trace.push(command);
    expected.push([result, ...u.words(), ...lamps].join(" "));
  }
  function reset() {
    stop();
    u.reset();
    snap("R");
  }
  function raw(envelope, want) {
    const result = u.raw(...envelope);
    snap("E " + envelope.join(" "), result);
    if (want !== undefined) check.equal(result, want, envelope.join(" "));
    return result;
  }
  const send = (event, want) => raw(u.envelope(...event), want);
  const run = (events) => events.map((e) => send(e));
  function render(n) {
    check.ok(Number.isInteger(n) && n >= 0);
    const pcm = u.render(n);
    audio.push(Buffer.from(pcm.buffer));
    snap("B " + n);
    return pcm;
  }
  function stable() {
    const r = state();
    for (const p of r.peers)
      if (p.online && !p.paused)
        for (const k of ["rev", "drive", "tone", "level"]) check.equal(p[k], r[k]);
    for (const k of ["starved", "missing", "dropped", "clipped"]) check.equal(r[k], 0, k);
  }
  function idle() {
    const r = state();
    check.equal(r.active + r.gates, 0);
    for (const p of r.peers)
      check.equal(p.held + p.latched + p.commands + p.buttons + p.sustain + p.chooser, 0);
    stable();
  }
  const evidence = { rate: 48000, block: 64, r90: [] };
  for (const [edits, hash] of [
    [[], "38df0953"],
    [[[W, 2, 0, 92]], "42465b4e"],
    [
      [
        [W, 2, 0, 92],
        [A, 1, 176, 49, 1],
      ],
      "31efdbd0",
    ],
    [
      [
        [W, 2, 0, 92],
        [A, 1, 176, 49, 1],
        [W, 2, 2, 81],
      ],
      "ec93d379",
    ],
  ]) {
    reset();
    for (const ev of edits) send(ev, 1);
    const out = new Int16Array(184320);
    let frame = 0;
    function advance(f) {
      if (f === frame) return;
      const pcm = render((f - frame) / 64);
      for (let i = 0; i < pcm.length; i += 2) {
        check.equal(pcm[i], pcm[i + 1]);
        out[frame++] = pcm[i];
      }
    }
    for (const [f, t, s, n, v] of ref.notes)
      if (f < out.length) {
        advance(f);
        send([A, t, s, n, v], s === 192 ? 9 : 0); // program 0 already selected
      }
    advance(out.length);
    idle();
    const r = state();
    check.equal(r.attacks, 8);
    check.equal(r.steals, 0);
    const sum = crc(Buffer.from(out.buffer));
    check.equal(sum, hash);
    evidence.r90.push({
      revision: r.rev,
      values: [r.drive, r.tone, r.level],
      frames: frame,
      channelCRC: sum,
    });
  }
  // Original paired shortcuts from the Atlas trace under an independently sustained B4.
  reset();
  run([key(A), sustain(A), key(A, 71, false)]);
  const edges = ref.r86.filter(
    ([f, c, s, n]) => f <= 25472 && c === 1 && (s === 144 || s === 128) && [24, 25, 98, 86].includes(n),
  );
  check.equal(edges.length, 12);
  for (const [f, c, s, n, v] of edges) {
    render((f - state().frame) / 64);
    send([A, c, s, n, v], 0);
    const {
      peers: [a, p, w],
      rev,
      owners71,
    } = state();
    check.equal(rev, 1);
    check.equal(owners71, 1);
    check.equal(a.latched, 1);
    check.equal(p.page + w.page, 0);
    check.equal(a.page, Number(f >= 6272 && f < 25472));
  }
  send(sustain(A, false));
  render(512);
  idle();
  evidence.r86 = { edges: edges.length, changesAt: [6272, 25472], sustained: true };
  // Simultaneous events use the same observed revision and same render boundary.
  const permutations = [
    [0, 1, 2],
    [0, 2, 1],
    [1, 0, 2],
    [1, 2, 0],
    [2, 0, 1],
    [2, 1, 0],
  ];
  const races = [];
  for (const order of [
    [A, W],
    [W, A],
    [P, W],
    [W, P],
  ]) {
    reset();
    send(left());
    const frame = [u.envelope(A, 1, 176, 48, 1), u.envelope(...key(P, 26)), u.envelope(W, 2, 0, 103)];
    const codes = order.map((id) => raw(frame[id]));
    const r = state();
    const answers = { "0,2": [92, 2, 3], "2,0": [104, 3, 1], "1,2": [119, 2, 3], "2,1": [103, 2, 3] };
    check.deepEqual([r.drive, r.rev, codes[1]], answers[order.join()]);
    check.equal(codes[0], 1);
    check.equal(r.frame, 0);
    stable();
    races.push({ order, codes, drive: r.drive, rev: r.rev });
  }
  // All three touch Drive at the same sample boundary, before any render.
  for (const order of permutations) {
    reset();
    send(left());
    const frame = [u.envelope(A, 1, 176, 48, 1), u.envelope(...key(P, 26)), u.envelope(W, 2, 0, 103)];
    const codes = order.map((id) => raw(frame[id]));
    const r = state();
    const first = order[0];
    const expectedDrive = [92, 120, 104][first];
    check.equal(r.drive, expectedDrive);
    check.equal(r.rev, first === A ? 2 : 3);
    check.equal(r.frame, 0);
    check.equal(r.conflicts, first === A ? 2 : 1);
    check.equal(r.tone, first === P ? 104 : 47);
    check.equal(r.level, first === P ? 92 : 80);
    stable();
    races.push({ order, codes, drive: r.drive, rev: r.rev });
  }
  evidence.simultaneous = races;
  reset();
  send([A, 6, 1]);
  const lights = Array.from({ length: 40 }, (_, i) => u.led(i));
  send([W, 2, 0, 2], 1);
  check.deepEqual(
    Array.from({ length: 40 }, (_, i) => u.led(i)),
    lights,
  );
  send([A, 1, 176, 48, 127], 1);
  check.equal(state().drive, 1);
  send([A, 6, 0]);
  check.notDeepEqual(
    Array.from({ length: 40 }, (_, i) => u.led(i)),
    lights,
  );
  send([A, 7], 4);
  send([A, 1, 176, 48, 127], 1);
  send([A, 1, 176, 48, 127], 2);
  send([W, 2, 1, 128], 8);
  send([P, 1, 176, 48, 1], 8);
  send([A, 0, 176, 49, 1], 9);
  send([A, 1, 176, 55, 1], 9);
  send([A, 1, 176, 49, 2], 9);
  send([A, 0, 144, 128, 42], 8);
  check.equal(state().rev, 4);
  idle();
  // Key routing is chosen on press, including both sides of the wrapper boundary.
  reset();
  send(key(P, 24));
  send(left());
  send(key(P, 24, false));
  check.equal(state().gates, 0);
  send(key(P, 26), 1);
  send(left(false));
  send(key(P, 26, false));
  check.equal(state().attacks, 1);
  check.equal(state().rev, 2);
  run([left(), key(P, 22), ...tap(P, 24), key(P, 22, false)]);
  check.equal(state().rev, 2);
  for (const n of [21, 23, 47, 48, 59, 60, 71, 72, 108]) {
    send(key(P, n));
    check.equal(state().gates, Number(n >= 48 && n <= 71));
    send(key(P, n, false));
    render(400);
  }
  send(left(false));
  render(500);
  idle();
  // Simultaneous local views, orphaned presses, untrusted old epochs and retries.
  for (let id = 0; id < 3; ++id) {
    reset();
    for (const other of [A, P, W]) run([key(other), sustain(other), key(other, 71, false)]);
    if (id === A) run([...choose, [A, 1, 144, 25, 127]]);
    if (id === P) run([left(), key(P, 23)]);
    if (id === W)
      run([
        [W, 4, 1],
        [W, 5, 2],
      ]);
    const old = u.envelope(...key(id));
    send([id, 8, 0]);
    send(key(id), 7);
    check.equal(state().owners71, 7 ^ (1 << id));
    const disconnected = state().peers[id];
    check.equal(
      disconnected.commands + disconnected.buttons + disconnected.sustain + disconnected.chooser,
      0,
    );
    if (id === A) check.equal(u.led(32), 0);
    const next = u.envelope(id, 8, 1);
    raw(next, 0);
    raw(next, 5);
    raw(old, 5);
    send([id, 7], 4);
    check.equal(state().owners71, 7 ^ (1 << id));
    const press = u.envelope(...key(id));
    raw(press, 0);
    raw(press, 6);
    check.equal(state().owners71, 7);
    send([id, 9]);
    check.equal(state().owners71, 7 ^ (1 << id));
    send([id, 10]);
    idle();
    check.equal(state().retired, 2);
    check.equal(state().duplicates, 1);
  }
  // All permutations of three gate owners releasing on separate pedals.
  for (const order of permutations) {
    reset();
    for (const id of [A, P, W]) run([key(id), sustain(id), key(id, 71, false)]);
    render(50);
    let mask = 7;
    for (const id of order) {
      mask ^= 1 << id;
      send(sustain(id, false));
      render(12);
      check.equal(state().owners71, mask);
      check.equal(state().attacks, 1);
      check.equal(state().releases, Number(!mask));
    }
    render(450);
    idle();
  }
  // A command and an older sustained pitch can share the same physical key.
  reset();
  run([sustain(P), ...tap(P, 24), left(), key(P, 24)]);
  check.equal(state().drive, 15);
  check.equal(state().peers[P].latched, 1);
  check.equal(state().peers[P].commands, 1);
  check.equal(state().gates, 1);
  run([left(false), sustain(P, false), key(P, 24, false)]);
  send(key(P, 20), 9);
  send(key(P, 109), 9);
  render(500);
  idle();
  // The original SF2 has a finite B4. A held gate must never swallow a new attack.
  reset();
  run([key(A), sustain(A), key(A, 71, false)]);
  render(476);
  check.equal(state().active, 1);
  render(1);
  check.equal(state().active, 0);
  check.equal(state().owners71, 1);
  send(key(P));
  render(4);
  check.equal(state().attacks, 2);
  check.equal(state().active, 1);
  check.equal(state().owners71, 3);
  send(sustain(A, false));
  check.equal(state().owners71, 2);
  send(key(P, 71, false));
  render(500);
  idle();
  evidence.b4 = { naturalEnd: 30528, secondStrike: 2 };
  // Seven pitches exceed the six voices. A second owner can revive a stolen pitch.
  reset();
  for (let n = 48; n < 55; n++) send(key(P, n));
  check.equal(state().active, 6);
  check.equal(state().steals, 1);
  send(key(W, 48));
  check.equal(state().attacks, 8);
  check.equal(state().steals, 2);
  render(24);
  send([W, 10]);
  idle();
  // A recorded run is a stream of source/session/sequence/op/a/b/c/revision tuples.
  reset();
  const first = audio.length;
  const steps = walk.map(([title, detail, events, rev, owners], i) => {
    const commands = events.map((e) => {
      const packet = u.envelope(...e),
        code = raw(packet);
      check.equal(
        code,
        e[1] === 7
          ? 4
          : i === 4
            ? 3
            : e[1] === 2 || (e[1] === 1 && e[2] === 176) || (i === 2 && e[2] === 144)
              ? 1
              : 0,
      );
      return [...packet, code];
    });
    const blocks = i === walk.length - 1 ? 480 : 30;
    const pcm = render(blocks);
    stable();
    const r = state();
    check.equal(r.rev, rev);
    check.equal(r.owners71, owners);
    check.equal(r.attacks, 1);
    check.equal(r.releases, Number(!owners));
    check.equal(r.active, Number(!!owners));
    const [a, p, w] = r.peers;
    check.deepEqual([a.page, p.page, w.page], [+(i >= 8), +(i >= 1 && i < 9), +(i < 5)]);
    check.deepEqual([a.focus, p.focus, w.focus], [+(i >= 3), +(i > 0), i >= 5 && i < 11 ? 2 : 0]);
    check.equal(a.chooser, +(i === 7));
    if (i === 3) check.deepEqual([a.tone, p.tone, w.tone], [105, 105, 104]);
    if (i === 4) check.equal(w.tone, 105);
    if (i === 11) check.equal(a.drive, 119);
    return {
      title,
      detail,
      commands,
      blocks,
      frame: r.frame,
      values: [rev, r.drive, r.tone, r.level],
      owners,
      views: r.peers.map((p) => [p.rev, p.page, p.focus, p.online, p.sustain, p.b4, p.chooser]),
      crc32: crc(Buffer.from(pcm.buffer)),
    };
  });
  idle();
  const end = state();
  check.equal(end.conflicts, 1);
  check.equal(end.stale, 2);
  evidence.walk = {
    steps: steps.length,
    frames: end.frame,
    stereoCRC: crc(Buffer.concat(audio.slice(first))),
    conflicts: end.conflicts,
    stale: end.stale,
  };
  stop();
  const scratch = "build/r94";
  const path = scratch + "/comparison.pcm";
  const native = spawnSync(scratch + "/native", [path], {
    input: trace.join("\n") + "\n",
    encoding: "utf8",
    maxBuffer: 32 * 1024 * 1024,
    env: { ...process.env, UBSAN_OPTIONS: "halt_on_error=1" },
  });
  check.equal(native.status, 0, native.stderr);
  const nativeRows = native.stdout.trim().split("\n");
  check.equal(nativeRows.length, expected.length);
  for (let i = 0; i < expected.length; ++i) check.equal(nativeRows[i], expected[i], trace[i]);
  const bytes = Buffer.concat(audio);
  check.ok(fs.readFileSync(path).equals(bytes), "Native and WASM stereo PCM mismatch");
  fs.unlinkSync(path);
  evidence.match = { observations: expected.length, frames: bytes.length / 4, stereoCRC: crc(bytes) };
  save("web/r94/replay.json", {
    rate: 48000,
    block: 64,
    presets: require("../build/r94/REED/presets.json"),
    sources: ["APC", "P-85", "Browser"],
    operations: [
      "keybed",
      "panel",
      "set",
      "preset",
      "navigate",
      "focus",
      "holdFeedback",
      "lateFeedback",
      "connect",
      "release",
      "panic",
    ],
    results: [
      "ok",
      "applied",
      "noChange",
      "conflict",
      "oldFeedback",
      "oldSession",
      "duplicate",
      "offline",
      "invalid",
      "unbound",
      "full",
    ],
    views: "revision,page,focus,online,sustain,B4,chooser",
    format: "source,session,sequence,op,a,b,c,observedRevision,result",
    steps,
  });
  save("r94/results.json", evidence);
  console.log(JSON.stringify(evidence));
})().catch((e) => {
  console.error(e);
  process.exitCode = 1;
});
