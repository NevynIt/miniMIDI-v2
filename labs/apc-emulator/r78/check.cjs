// Deterministic service windows. The native runner receives the same raw actions
// as WASM. Compare the rendered stereo PCM and each requested panel snapshot.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const { spawnSync } = require("node:child_process");
const crypto = require("node:crypto");
const hash = (bytes) => crypto.createHash("sha256").update(bytes).digest("hex");
require("../web/set/session.js");
const factory = require("../build/r78/engine.js");
async function run() {
  const m = await factory(),
    h = NightSet(m),
    commands = [],
    output = [];
  const examples = [],
    stats = { frames: 0, packets: 0, checks: 0 },
    results = {};
  let now = 0,
    take = null;
  function cmd(...args) {
    commands.push(args.join(" "));
  }
  function boot(name, fresh = true, keep = true) {
    cmd(0, +fresh);
    h.boot(fresh);
    now = 0;
    take = keep ? { name, boot: fresh ? "seed NIGHT 8" : "restart same card", steps: [] } : null;
    if (take) examples.push(take);
  }
  function mark(title, want = {}) {
    const s = h.read();
    cmd(3);
    output.push(
      Buffer.from(m.HEAPU8.slice(m._readSet(), m._readSet() + 256)),
      Buffer.from(s.leds),
      Buffer.from(s.pixels)
    );
    if (take)
      take.steps.push({
        frame: now,
        check: title,
        expected: want,
        oled: s.lines,
        oledSHA256: hash(s.pixels),
        lamps: [...Array(128).keys()]
          .filter((n) => s.leds[n * 3 + 2])
          .map((n) => Array.from(s.leds.slice(n * 3, n * 3 + 3))),
      });
    stats.checks++;
    for (const [k, v] of Object.entries({
      starved: 0,
      missing: 0,
      dropped: 0,
      clips: 0,
      overflow: 0,
      broken: 0,
      ...want,
    }))
      assert.deepEqual(s[k], v, title + " / " + k + " at " + now);
    return s;
  }
  function render(frames) {
    assert.equal(frames % 64, 0);
    let chunks = [];
    for (let left = frames; left > 0; ) {
      const n = Math.min(32, left / 64);
      cmd(2, n);
      const data = Buffer.from(h.render(n).slice().buffer);
      output.push(data);
      chunks.push(data);
      now += n * 64;
      stats.frames += n * 64;
      left -= n * 64;
    }
    const joined = Buffer.concat(chunks);
    return new Int16Array(joined.buffer, joined.byteOffset, frames * 2);
  }
  function send(port, status, n, v) {
    cmd(1, port, status, n, v, Math.floor(now / 48));
    stats.packets++;
    h.input(port, [status, n, v], now / 48);
    if (take) take.steps.push([now, port, status, n, v]);
  }
  const down = (n) => send(1, 144, n, 127),
    up = (n) => send(1, 128, n, 0),
    tap = (n) => {
      down(n);
      up(n);
    };
  const shift = (n) => {
    down(98);
    tap(n);
    up(98);
  };
  const turn = (k, d) => send(1, 176, k + 47, (128 + d) % 128);
  const go = (n) => {
    shift(86);
    tap(n);
  };
  const key = (n, v) => send(0, v ? 144 : 128, n, v || 0),
    pedal = (on) => send(0, 176, 64, on ? 127 : 0);
  const draft = () => [32, 28, 32, 5, 5, 6, 23, 37, 15, 14, 7].forEach(tap);
  const cancel = (n) => {
    cmd(4, n);
    h.cancel(n);
  };
  const peak = (data) => data.reduce((max, v) => Math.max(max, Math.abs(v)), 0);
  boot("Factory score");
  mark("Card ready", {
    name: "NIGHT 8",
    verified: 183414,
    preload: 6140,
    armed: 0,
    playing: 0,
    first: 0,
    page: 6,
  });
  tap(91);
  const whole = render(737280);
  const left = whole.filter((v, i) => !(i % 2));
  assert.deepEqual(
    left,
    whole.filter((v, i) => i % 2)
  );
  assert.equal(
    left.findIndex((v) => v !== 0),
    11530
  );
  results.night = hash(left);
  assert.equal(results.night, "104d387fbc025ba55ab19858d317c6deb0e2fc9a0259c2eaac3f149ce7d84625");
  mark("Eight bars end", {
    playing: 0,
    events: 350,
    attacks: 122,
    voices: 5,
    steals: 0,
    down: 0,
    peak: 20643,
  });
  boot("Eight Pocket blocks, soft to loud");
  const kit = ["Kick", "Snare", "Hat", "Open", "Clap", "Low", "High", "Ride"];
  results.peaks = {};
  for (let i = 0; i < 8; i++) {
    const j = 16 - (i >> 2) * 16 + (i % 4) * 2;
    let peaks = [];
    for (const [k, offset] of [0, 1, 8, 9].entries()) {
      let v = [32, 64, 96, 127][k];
      tap(j + offset);
      const out = render(24576);
      const s = mark(kit[i] + " " + v, { lastVoice: i, lastVelocity: v, down: 0, pocket: 0, steals: 0 });
      assert.equal(new Set([0, 1, 8, 9].map((n) => s.leds[(n + j) * 3 + 2])).size, 1);
      assert.equal(s.leds[(j + offset) * 3], [145, 147, 149, 150][k]);
      assert(peak(out) > (peaks.at(-1) || 0));
      peaks.push(peak(out));
    }
    results.peaks[kit[i]] = peaks;
  }
  mark("Release all", { hits: 32, attacks: 32 });
  boot("Play both sides and change pages under sustain");
  key(59, 90);
  key(60, 90);
  render(3200);
  pedal(1);
  key(59);
  key(60);
  mark("B3 and C4 under pedal", { pedal: 1, reed: 1, bells: 1, down: 0 });
  shift(86);
  down(24);
  render(3200);
  const preview = mark("Preview Voice", { page: 6, choosing: 1, pedal: 1, reed: 1, bells: 1 });
  assert.equal(preview.leds[24 * 3 + 2], 3);
  up(24);
  tap(34);
  turn(1, 5);
  key(60, 87);
  render(3200);
  mark("New C4 is Soft", { low: 3, split: 65, soft: 1, bells: 1, reed: 1, pedal: 1, down: 1 });
  go(39);
  render(1600);
  key(60);
  pedal(0);
  render(96000);
  mark("Files and release", { page: 7, pedal: 0, down: 0, reed: 0, bells: 0, soft: 0, steals: 0 });
  boot("Break on bar five");
  tap(91);
  render(300032);
  go(35);
  tap(1);
  mark("Pending Halo break", { queued: 1, playing: 1, halo: 0 });
  render(68608);
  mark("Bar 5 still outside the window", { position: 368640, launches: 0 });
  render(64);
  mark("Next window applies one break", { launches: 1, launchAt: 368640, queued: -1, halo: 1 });
  tap(0);
  tap(2);
  render(92160);
  mark("Return cancelled", { launches: 1, queued: -1, halo: 1 });
  tap(91);
  const pos = h.read().position;
  render(19200);
  mark("Pause", { paused: 1, position: pos });
  tap(91);
  render(64);
  tap(81);
  render(144000);
  mark("Stop rewinds", { playing: 0, position: 0, down: 0, halo: 0 });
  boot("Edit, record and save JAZZ 90");
  tap(34);
  go(24);
  turn(1, 5);
  tap(34);
  tap(39);
  turn(8, -28);
  go(35);
  tap(33);
  tap(93);
  mark("Arm T4", { first: 1, armed: 1, playing: 0, main: 72, split: 65, kit: 2, low: 3, ember: 0 });
  render(11520);
  key(69, 97);
  render(7680);
  key(69);
  tap(93);
  tap(81);
  mark("First note starts once", { rows: 2, attacks: 1, armed: 0, recording: 0, position: 0, down: 0 });
  go(39);
  draft();
  mark("Save preview only", { mode: 3, name: "NIGHT 8", commits: 0, boot: "" });
  tap(64);
  const expected = {
    name: "JAZZ 90",
    rows: 2,
    kit: 2,
    ember: 0,
    first: 1,
    main: 72,
    split: 65,
    low: 3,
    high: 1,
    dirty: 0,
    armed: 0,
    playing: 0,
    revision: 1,
  };
  mark("Saved under a new name", { ...expected, count: 2, commits: 1, boot: "" });
  function listening() {
    render(48000);
    tap(91);
    const pcm = render(49152);
    tap(81);
    render(48000);
    return hash(pcm);
  }
  results.take = listening();
  boot("Explicit recall and separate boot", false);
  mark("No boot was marked", { name: "NIGHT 8", boot: "", main: 100, first: 0, rows: 0 });
  go(39);
  tap(25);
  tap(33);
  tap(67);
  mark("Load from folder 2", { ...expected, recalls: 1, verified: 183414 });
  assert.equal(listening(), results.take, "restored T4 and band audio");
  tap(39);
  tap(66);
  mark("Mark boot explicitly", { boot: "JAZZ 90" });
  boot("Start from marked folder", false);
  mark("Marked boot recalled", { ...expected, boot: "JAZZ 90" });
  assert.equal(listening(), results.take);
  go(39);
  draft();
  tap(64);
  mark("Wrong track cannot replace", { mode: 4, revision: 1, commits: 2 });
  tap(13);
  tap(13);
  turn(8, -7);
  draft();
  tap(65);
  mark("Replace, same name", { mode: 1, revision: 2, commits: 3, main: 65, dirty: 0 });
  boot("Replacement on boot", false);
  mark("Latest revision", { ...expected, boot: "JAZZ 90", main: 65, revision: 2 });
  boot("Manual Play keeps a rest");
  tap(93);
  tap(91);
  render(11520);
  key(50, 74);
  render(4800);
  key(50);
  tap(93);
  tap(81);
  mark("Manual start and end", { rows: 2, playing: 0, recording: 0 });
  render(96000);
  tap(91);
  assert(peak(render(11520)) <= 1);
  assert(peak(render(2048)) > 100);
  tap(81);
  // Further software edge cases, independent of the physical test card.
  boot("", true, false);
  go(39);
  down(64);
  draft();
  up(64);
  mark("Held confirm ignored", { mode: 3, commits: 0 });
  down(64);
  cancel(64);
  up(64);
  mark("Pointer cancel", { commits: 0, mode: 3 });
  tap(13);
  tap(13);
  draft();
  shift(86);
  tap(38);
  up(64);
  mark("Page departure cancels save", { commits: 0, page: 6, count: 1 });
  key(71, 100);
  pedal(1);
  go(39);
  tap(33);
  tap(67);
  mark("Held B4 blocks destructive reload", { down: 1, pedal: 1, recalls: 0, loading: 1 });
  cancel(128);
  render(120000);
  mark("Blur clears stale gesture and notes", { down: 0, pedal: 0, loading: 0, mode: 1, bells: 0 });
  go(38);
  tap(24);
  render(1280);
  tap(36);
  let tail = hash(render(4096));
  boot("", true, false);
  tap(24);
  render(1280);
  assert.equal(hash(render(4096)), tail, "kit change left ringing hit alone");
  const tones = new Set();
  for (let i = 0; i < 8; ++i) {
    boot("", true, false);
    tap(i + 32);
    tap(24);
    tones.add(hash(render(8192)));
  }
  assert.equal(tones.size, 8);
  shift(81);
  assert.equal(peak(render(256)), 0);
  shift(91);
  mark("Panic resumes silently", { down: 0, panic: 0 });
  boot("", true, false);
  go(39);
  draft();
  tap(64);
  const wav = fs.readFileSync("build/r78/labs/dsp-vm/build-r76/NIGHT 8/Kit/Hits/Kick.wav");
  const disk = Buffer.from(h.card().buffer, h.card().byteOffset, h.card().length);
  const offset = disk.lastIndexOf(wav);
  assert(offset > disk.indexOf(wav) && disk.indexOf(wav) !== -1);
  tap(24);
  tap(33);
  tap(67);
  turn(8, -8);
  cmd(5, offset + 333);
  disk[offset + 333] ^= 1;
  tap(25);
  tap(33);
  tap(67);
  mark("Damaged copied Kick refused", { name: "NIGHT 8", main: 92, dirty: 1, recalls: 1 });
  // The 56-event sector extension is bounded. An oversized part remains playable in RAM.
  boot("", true, false);
  tap(93);
  tap(91);
  for (let i = 0; i < 29; ++i) {
    key(60, 40);
    render(640);
    key(60);
    render(6400);
  }
  tap(81);
  go(39);
  draft();
  const refused = mark("Oversize take", { commits: 0, count: 1, rows: 58, dirty: 1, mode: 2 });
  assert.match(refused.message, /56 events/);
  tap(13);
  tap(13);
  go(35);
  tap(39);
  mark("Clear only T4", { rows: 0, dirty: 0 });
  // Pause with a held key while recording. Finalize the part, keep the direct monitor.
  boot("", true, false);
  tap(93);
  tap(91);
  pedal(1);
  key(67, 69);
  render(1536);
  tap(91);
  mark("Paused partial take", { rows: 4, paused: 1, recording: 0, held: 1, pedal: 1 });
  key(67);
  pedal(0);
  tap(81);
  render(64000);
  tap(91);
  render(8192);
  tap(81);
  render(64000);
  mark("No stranded take note", { pedal: 0, held: 0, down: 0, bells: 0 });
  // Share one six-voice sampler under the band. Stolen strikes still own their releases.
  boot("", true, false);
  tap(91);
  render(11584);
  pedal(1);
  for (const n of [60, 62, 64, 65]) key(n, 60);
  tap(24);
  render(1024);
  const busy = mark("Pressure", { held: 4, pedal: 1, voices: 6 });
  assert(busy.steals >= 2);
  results.pressure = { peakVoices: busy.voices, steals: busy.steals };
  for (const n of [60, 62, 64, 65]) key(n);
  go(24);
  pedal(0);
  tap(81);
  render(120000);
  mark("Pressure released", { down: 0, held: 0, reed: 0, bells: 0, pocket: 0 });
  const raw = Buffer.concat(output);
  const result = spawnSync("build/r78/native", [], {
    input: commands.join("\n") + "\n",
    maxBuffer: raw.length + 65536,
    env: { ...process.env, UBSAN_OPTIONS: "halt_on_error=1" },
  });
  if (result.status !== 0) throw new Error(result.stderr.toString() + " " + result.error);
  if (!raw.equals(result.stdout))
    throw new Error("Native mismatch at byte " + raw.findIndex((v, i) => result.stdout[i] !== v));
  const replay = {
    format: "APC R78 / 1",
    rate: 48000,
    block: 64,
    input:
      "[absolute frame, cable 0 keys or 1 panel, status, a, b] in order. Start each case from frame zero. Service [previous, frame) before input. A check observes current state. Lamp triples go to cable 1. Unlisted lamps are off. Seed starts a fresh virtual card. Keep same-card cases in sequence.",
    physical:
      "R61 only. Compare against a disposable copy. Use OLED text and held lights for camera checks. Exact PCM, display hash and frame boundaries are offline expectations.",
    examples,
  };
  const files = {
    "web/set/r61.json": replay,
    "r78/results.json": { ...stats, ...results, combinedSHA256: hash(raw) },
  };
  for (const [file, value] of Object.entries(files)) {
    const bytes = JSON.stringify(value, null, file.startsWith("web") ? 0 : 2) + "\n";
    if (process.argv.includes("--write")) fs.writeFileSync(file, bytes);
    else assert.equal(fs.readFileSync(file, "utf8") === bytes, true, file);
  }
  console.log("Native/WASM matched", stats, results.peaks, results.take);
}
run().catch((e) => {
  console.error(e);
  process.exitCode = 1;
});
