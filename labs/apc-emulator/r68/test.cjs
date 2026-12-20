const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { spawnSync } = require("node:child_process");
const { start, ports, pad } = require("./runner.cjs");
const eq = assert.deepEqual;
const trace = [];
const fresh = () => start(trace);
const cases = [];
function keep(name, r) {
  const final = r.checkpoint("End");
  eq(final.dropped, 0, name);
  eq(final.held, [0, 0], name);
  eq(final.pedals, [false, false], name);
  eq(final.launches, 0, name);
  cases.push({ name, events: r.events.slice(), checkpoints: r.checkpoints.slice(), midi: r.midi() });
}
async function orders() {
  for (const cross of [true, false])
    for (const reverse of [false, true])
      for (const shiftUp of [false, true])
        for (const gap of [0, 20, 39, 40, 41, 160]) {
          const r = await fresh();
          r.option("strategy", cross);
          r.down(71, 0);
          r.wait(8);
          r.chord(reverse, shiftUp, gap);
          const opens = !reverse || gap < 40;
          eq(!!r.ui().selecting, opens);
          r.checkpoint("B4 held");
          if (opens) r.tap(pad(3));
          eq(r.ui().page, opens ? 3 : 6);
          r.up(71, 0);
          r.wait(12);
          const expected = [[0, 0, 144, 71, 95]];
          if (cross && !opens)
            expected.push([48, 0, 176, 64, 127], [8 + gap + (shiftUp ? 16 : 8), 0, 176, 64, 0]);
          expected.push([r.ms() - 12, 0, 128, 71, 0]);
          eq(r.midi(), expected);
          eq(r.count("hit"), 0);
          keep(
            (cross ? "A" : "B") +
              " / " +
              (reverse ? "trigger first" : "Shift first") +
              " / " +
              gap +
              " ms / " +
              (shiftUp ? "Shift" : "trigger") +
              " up first",
            r
          );
        }
}
async function grid(cross) {
  const r = await fresh();
  r.option("strategy", cross);
  r.chord();
  eq(r.lamps.get(38), [150, 38, 28]);
  eq(r.lamps.get(32), [150, 32, 36]);
  eq(r.lamps.get(7)[2], 0);
  r.tap(7);
  eq(r.ui().selecting, 1);
  r.chord();
  eq(r.ui().selecting, 0);
  r.option("probes", true);
  for (let i = 0; i < 40; i++) {
    r.chord(i % 2 === 1, i % 4 >= 2, 9);
    const n = pad(i);
    r.down(n);
    r.down(n);
    eq(r.ui().candidate, i);
    eq(r.lamps.get(n), [150, n, 3]);
    r.wait(4);
    r.send(1, [144, n, 0]);
    eq([r.ui().page, r.ui().selecting, r.ui().candidate], [i, 0, -1]);
    r.up(n); // duplicate up must not reach the destination
    eq(r.actions.length, 0);
    if (i % 8 === 7) r.checkpoint("Through " + (i + 1));
  }
  r.option("probes", false);
  eq(r.ui().page, 6);
  keep((cross ? "A" : "B") + " / all 40 positions including release by velocity zero", r);
}
async function collisions(cross) {
  const r = await fresh();
  r.option("strategy", cross);
  r.page(3);
  r.down(71, 0);
  r.wait(4);
  r.pedal(true);
  r.wait(120);
  r.up(71, 0);
  r.wait(4);
  eq(r.state().held, [1, 0]);
  r.down(98);
  r.wait(10);
  if (!cross) r.tap(86);
  r.up(98);
  eq(!!r.ui().selecting, !cross);
  r.checkpoint("Sustain already down");
  if (!cross) r.tap(32);
  eq(r.state().held, [1, 0]);
  r.pedal(false);
  r.wait(4);
  eq(r.midi(), [
    [40, 0, 144, 71, 95],
    [44 + (cross ? 40 : 0), 0, 176, 64, 127],
    [164, 0, 128, 71, 0],
    [r.ms() - 4, 0, 176, 64, 0],
  ]);
  keep((cross ? "A" : "B") + " / change page while sustaining B4", r);

  const k = await fresh();
  k.option("strategy", cross);
  k.down(71, 0);
  k.wait(4);
  k.pedal(true);
  k.wait(9);
  k.up(71, 0);
  k.wait(4);
  k.down(98);
  k.up(98);
  eq(k.ui().selecting, 0);
  eq(k.midi()[1], [cross ? 13 : 4, 0, 176, 64, 127]);
  eq(k.state().held, [1, 0]);
  k.checkpoint("Key release forces a pending pedal through");
  k.pedal(false);
  k.wait(8);
  keep((cross ? "A" : "B") + " / key between pedal and Shift", k);

  const f = await fresh();
  f.option("strategy", cross);
  f.down(98);
  f.down(71, 2);
  f.pedal(true, 2);
  eq(f.send("unpaired-panel", [144, 86, 127]), false);
  f.up(98);
  f.up(71, 2);
  f.down(98, 2);
  f.pedal(true);
  f.wait(65);
  f.up(98, 2);
  f.down(71, 0);
  f.wait(4);
  f.up(71, 0);
  f.wait(4);
  eq(f.ui().selecting, 0);
  eq(f.state().held, [1, 2]);
  f.checkpoint("Guest Shift pitch and pedal have independent ownership");
  f.pedal(false);
  f.wait(5);
  eq(f.state().held, [0, 2]);
  f.pedal(false, 2);
  f.wait(6);
  keep((cross ? "A" : "B") + " / foreign pitch 98, B4 and CC64", f);
}
async function loss(cross, which) {
  const r = await fresh();
  r.option("strategy", cross);
  r.down(71, 0);
  r.down(71, 2);
  r.pedal(true, 2);
  r.chord();
  r.down(32);
  r.wait(5);
  r.event({ connect: which, on: false });
  r.wait(8);
  eq([r.ui().selecting, r.ui().candidate, r.ui().shiftDown], [0, -1, 0]);
  eq(r.state().held, [0, 1]);
  eq(r.state().pedals, [false, true]);
  r.checkpoint("APC lost, guest stays live");
  eq(r.up(32), false);
  eq(r.up(71, 0), false);
  r.event({ connect: which, on: true });
  r.up(32);
  r.up(71, 0);
  eq(r.ui().page, 6);
  r.pedal(true);
  r.wait(45);
  r.down(71, 0);
  r.wait(4);
  r.up(71, 0);
  r.event({ connect: which, on: false });
  r.wait(4);
  eq(r.state().held, [0, 1]);
  r.event({ connect: which, on: true });
  r.up(71, 2);
  r.pedal(false, 2);
  r.wait(4);
  r.chord();
  r.tap(38);
  eq(r.midi().filter((a) => a[1] === 0 && a[2] === 128).length, 2);
  keep((cross ? "A" : "B") + " / lose " + which + " during selection and sustain", r);
}

async function ownership(cross) {
  const r = await fresh();
  r.option("strategy", cross);
  r.page(1); // Steps
  r.down(24);
  r.down(71, 0);
  eq(r.count("step"), 1); // note belongs to step editor
  r.chord();
  r.up(24);
  r.up(71, 0);
  eq(r.midi(), []);
  r.down(35);
  r.event({ cancel: 35 });
  r.up(35);
  eq([r.ui().page, r.ui().selecting], [1, 1]);
  r.tap(35);
  r.down(71, 0);
  r.chord();
  r.down(39);
  r.down(35);
  r.up(39);
  r.up(35); // second pad is quarantined
  eq(r.ui().page, 7);
  r.tap(32, 28, 32, 5, 5, 6, 23, 37, 15, 14, 7);
  eq(r.v().files.draft, "JAZZ 90");
  r.down(64);
  r.chord();
  r.up(64);
  r.chord();
  eq(r.v().files.writes, 0);
  r.checkpoint("Cancel chooser while a Files confirmation is held");
  r.down(64);
  r.chord();
  r.tap(35);
  r.up(64);
  r.up(71, 0);
  r.wait(5);
  eq(r.ui().page, 3);
  eq(r.desk.session.files.snapshot().writes, 0);
  eq(r.count("step"), 1);
  eq(r.midi().length, 2);
  eq(r.count("hit"), 0);
  keep((cross ? "A" : "B") + " / captured step key, double touch, Files and Patterns", r);
}
function shifted(r, n) {
  r.down(98);
  r.tap(n);
  r.up(98);
}
async function controls() {
  const r = await fresh();
  for (let i = 0; i < 10; i++) {
    r.page(i);
    const before = r.state().strips[7].level;
    r.cc(55, 1);
    r.wait(4);
    eq(r.state().strips[7].level, before + 1);
    r.down(98);
    r.cc(55, -1);
    r.up(98);
    eq(r.state().strips[7].level, before);
    eq(r.state().bpm, 112);
    r.tap(91);
    r.wait(12);
    eq(r.state().playing, true);
    r.tap(91);
    eq(r.state().paused, true);
    r.tap(81);
    eq([r.state().step, r.state().paused], [0, false]);
  }
  r.page(0);
  shifted(r, 65);
  eq(r.v().sub, "Rows 6–10");
  shifted(r, 64);
  r.page(2);
  shifted(r, 65);
  assert.match(r.v().pads[0].label, /Clap/);
  shifted(r, 64);
  r.page(3);
  r.tap(84, 65);
  eq(r.state().tracks[1].mute, true);
  r.tap(65);
  r.tap(83, 65);
  eq(r.state().tracks[1].solo, true);
  r.tap(65);
  r.tap(82, 65);
  eq(r.state().tracks[1].enabled, false);
  r.tap(86, 66);
  eq(r.ui().track, 2);
  r.tap(85, 67);
  eq(r.ui().armed, 3);
  eq(r.state().playing, false);
  r.tap(91);
  eq(r.state().recorder, 3);
  r.tap(93);
  eq(r.state().recorder, -1);
  r.tap(81);
  r.tap(86, 71);
  eq(r.ui().track, 7); // Select plus track 8
  shifted(r, 93);
  r.tap(93);
  eq(r.ui().first, true);
  eq(r.ui().armed, 7);
  r.down(60, 2);
  r.up(60, 2);
  eq(r.state().playing, false);
  r.down(60, 0);
  r.wait(20);
  r.up(60, 0);
  r.wait(4);
  eq(r.state().recorder, 7);
  eq(r.state().sent[0], 2);
  r.tap(93, 81);
  r.checkpoint("First note starts once on the armed track");
  for (let i = 0; i < 4; i++) {
    shifted(r, 68 + i);
    eq(r.ui().bank, i);
  }
  shifted(r, 68);
  r.cc(48, 1);
  eq(r.state().strips[0].level, 76);
  shifted(r, 69);
  r.cc(48, 1);
  eq(r.state().strips[0].pan, 65);
  shifted(r, 70);
  r.cc(48, 1);
  eq(r.state().strips[0].routes, 7);
  r.page(8);
  r.tap(24);
  eq(r.state().tones[1], 0);
  r.page(9);
  r.tap(2);
  eq(r.state().fx[0], 2);
  shifted(r, 66);
  eq(r.ui().page, 8);
  shifted(r, 67);
  eq(r.ui().page, 9);
  r.down(71, 0);
  r.pedal(true);
  r.down(98);
  r.tap(86);
  r.tap(81);
  r.up(98);
  r.up(71, 0);
  r.pedal(false);
  eq(r.state().panic, true);
  eq(r.ui().selecting, 0);
  r.clearPeak();
  r.wait(8);
  eq(r.peak(), 0);
  shifted(r, 91);
  eq(r.state().panic, false);
  r.wait(20);
  keep("Printed roles, main, pause, recording and panic", r);
  r.page(3);
  r.tap(1);
  eq(r.count("launch"), 1); // positive control
  eq(r.actions.at(-1).track, -1);
}
async function drums() {
  const r = await fresh();
  for (let i = 0; i < 8; i++) {
    r.tap(pad(i));
    eq(r.ui().kit, i);
    r.tap(24);
  }
  const colors = new Set();
  for (let y = 0; y < 4; y++)
    for (let x = 0; x < 8; x++) {
      const i = 8 * (y + 1) + x,
        group = (y >> 1) * 4 + (x >> 1);
      r.tap(pad(i));
      const a = r.actions.at(-1);
      eq(
        [a.type, a.kit, a.voice, a.velocity],
        [
          "hit",
          7,
          group,
          [
            [96, 127],
            [32, 64],
          ][y % 2][x % 2],
        ]
      );
      colors.add(r.v().pads[i].color);
      eq(r.v().pads[i].color, r.v().pads[8 + 16 * (y >> 1) + 2 * (x >> 1)].color);
    }
  eq(colors.size, 8);
  assert.ok(r.peak() > 0 && r.peak() <= 1);
  console.log("Kit sweep · peak " + r.peak().toFixed(4) + " in silent stereo buffers");
  keep("Eight kits, eight colored blocks and four velocities", r);
}
async function isolate() {
  const ids = { keybed: "pair-A/0", panel: "pair-A/1", feedback: "pair-A/out", guest: "pair-B/0" };
  const r = await start(trace, ids);
  r.option("strategy", true);
  r.down(98);
  r.pedal(true, ids.guest);
  eq(r.ui().selecting, 0);
  r.down(71, ids.keybed);
  r.wait(5);
  r.pedal(true);
  eq(r.ui().selecting, 1);
  r.event({ blur: true });
  r.up(71, ids.keybed);
  r.pedal(false);
  r.pedal(false, ids.guest);
  r.up(98);
  r.wait(4);
  eq(
    r.midi().map((row) => row[1]),
    [ids.guest, ids.keybed, ids.keybed, ids.guest]
  );
  eq(r.state().held, [0, 0]);
  eq(r.ui().shiftDown, 0);
  const a = await start(),
    b = await start();
  a.page(3);
  b.chord();
  eq([a.ui().page, b.ui().page, a.ui().selecting, b.ui().selecting], [3, 6, 0, 1]);
}
async function repatch() {
  const r = await fresh();
  r.page(0);
  for (const port of [0, 2]) {
    r.down(71, port);
    r.pedal(true, port);
    r.up(71, port);
  }
  r.wait(8);
  eq(r.state().held, [1, 1]);
  r.tap(33); // remove Keys -> Pluck
  eq(r.state().held, [0, 1]);
  eq(r.state().pedals, [false, true]);
  r.checkpoint("Cut only the APC input to Pluck");
  r.tap(33);
  eq(r.state().held, [0, 1]);
  eq(r.state().pedals, [true, true]);
  r.down(71, 0);
  r.up(71, 0);
  r.wait(5);
  eq(r.state().held, [1, 1]);
  r.pedal(false);
  r.wait(5);
  eq(r.state().held, [0, 1]);
  r.pedal(false, 2);
  r.wait(5);
  keep("Cut and reconnect under two pedals", r);
}

(async () => {
  await orders();
  for (const cross of [false, true]) {
    await grid(cross);
    await collisions(cross);
    for (const which of ["panel", "keybed"]) await loss(cross, which);
    await ownership(cross);
  }
  await controls();
  await drums();
  await isolate();
  await repatch();
  const native = spawnSync(path.resolve(__dirname, "../build/r68/native"), [], {
    input: trace.join("\n") + "\n",
  });
  assert.ifError(native.error);
  assert.equal(native.status, 0, native.stderr.toString());
  console.log(
    "Native ASan/UBSan and browser WASM agree on all picker flags and ten fields for " +
      trace.filter((x) => x !== "-1").length +
      " transitions."
  );
  const file = path.resolve(__dirname, "../web/map/replay.json");
  const description = {
    format: "miniMIDI-R68-v1",
    source: "Synthetic APC Key 25 mk2 and separate keyboard. No captures.",
    init: "Fresh R31 session and R66 RAM catalog per case. Begin on Drums (07), panel shortcut, Select, Device. Strategy on means A. Probes on enables all 40 cells.",
    ports,
    sampleRateHz: 48000,
    framesPerBlock: 64,
    pollMs: 1,
    graceMs: 40,
    time: "Absolute milliseconds from case start. Advance whole blocks due at each millisecond and tick the picker. Process ties in file order. Compare after the stated event count at the checkpoint time.",
    encoding:
      "portId and bytes are raw inputs. option, connect, cancel and blur simulate host events. midi rows are expected musical [atMs,portId,status,data1,data2]. held and pedals are [APC,guest]. Candidate is zero based in physical reading order or -1.",
  };
  const content =
    JSON.stringify(description, null, 2).slice(0, -2) +
    ',\n  "cases": [\n' +
    cases
      .map(
        (c) =>
          '    {\n      "name": ' +
          JSON.stringify(c.name) +
          ',\n      "events": [\n' +
          c.events.map((e) => "        " + JSON.stringify(e)).join(",\n") +
          '\n      ],\n      "checkpoints": [\n' +
          c.checkpoints.map((e) => "        " + JSON.stringify(e)).join(",\n") +
          '\n      ],\n      "midi": ' +
          JSON.stringify(c.midi) +
          "\n    }"
      )
      .join(",\n") +
    "\n  ]\n}\n";
  if (process.argv[2] === "--write") fs.writeFileSync(file, content);
  else
    assert.ok(
      fs.readFileSync(file, "utf8") === content,
      "Published replay differs. Review before running node r68/test.cjs --write"
    );
  console.log(
    "Passed press order, release order, 0/20/39/40/41/160 ms, all 40 positions, 10 pages, 8 kits, guest isolation, track roles, recording and disconnects."
  );
})().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
