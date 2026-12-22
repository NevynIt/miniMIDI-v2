import { readFileSync, mkdirSync, writeFileSync } from "node:fs";
import { crc32 } from "node:zlib";
import assert from "node:assert/strict";
import { originals } from "./sources.js";
import { host, volume } from "./host.js";
import { plan, prepare, demand } from "./prepare.js";
import sd from "./sd.json" with { type: "json" };
const folder = process.argv[2];
if (!folder) throw Error("Supply a fresh folder");
mkdirSync(folder);
const ref = (p) => readFileSync(new URL(p, import.meta.url));
const crc = new Map(
  ref("crc.txt")
    .toString()
    .trim()
    .split("\n")
    .map((line) => {
      const [path, , code] = line.split(" ");
      return [path, parseInt(code, 16)];
    }),
);
const vectors = new Map(
  ref("vectors.txt")
    .toString()
    .trim()
    .split("\n")
    .slice(1)
    .map((l) => {
      const row = l.split(" ");
      return [row.slice(0, 3).join(" "), parseInt(row.at(-1), 16)];
    }),
);
function save(dir, files) {
  mkdirSync(folder + "/" + dir);
  mkdirSync(folder + "/" + dir + "/Waves");
  for (const [p, b] of files)
    writeFileSync(folder + "/" + dir + "/" + p, b, { flag: "wx" });
}
const inputs = originals();
const text = (s) => new TextEncoder().encode(s);
inputs.set(
  "Layers.dspreset",
  text(
    '<DecentSampler><groups><group rootNote="60" loNote="48" hiNote="84" tuning="-0.17" ampEnvAttack="0.003" ampEnvDecay="0.12" ampEnvSustain="0.7" ampEnvRelease="0.11" volume="0.8" pan="-30">' +
      '<sample path="Waves/Dusk.wav" loVel="1" hiVel="79" loopEnabled="true" loopStart="400" loopEnd="4399" loopDuringRelease="false"/>' +
      '<sample path="Waves/Dusk.wav" loVel="80" hiVel="127" loopEnabled="true" loopStart="400" loopEnd="4399" loopDuringRelease="false"/>' +
      '<sample path="Waves/Wood.wav" trigger="release" seqMode="round_robin" seqLength="2" seqPosition="1"/>' +
      '<sample path="Waves/Wire.wav" trigger="release" seqMode="round_robin" seqLength="2" seqPosition="2"/>' +
      "</group></groups></DecentSampler>",
  ),
);
inputs.set(
  "Bad.dspreset",
  text(
    '<DecentSampler><groups><group><sample path="Waves/Dusk.wav" loopCrossfade="7"/></group></groups></DecentSampler>',
  ),
);
const hashes = Array.from(inputs.values(), (b) => crc32(b));
for (const p of ["TIDE.WAV", "Tide.dspreset"])
  assert.equal(crc32(inputs.get(p)), crc.get(p));
save("in", inputs);
const reader = host(volume(inputs));
const cases = [],
  mix = new Int16Array(4000 * 96);
function open(name, path, n = 0) {
  return { name, dir: "in", reader, x: reader.scan(path, n) };
}
function copy(src, name, format = "keep", levels = "octaves") {
  const p = plan(src.x, { format, levels });
  assert.throws(() => prepare(reader, p, p.total - 1), /budget/);
  const c = prepare(reader, p, p.total);
  assert.equal(c.clipped, 0);
  assert.equal(
    Array.from(c.files.values()).reduce((s, b) => s + b.length, 0),
    p.total,
  );
  if (name === "T16" || name === "Dense" || name === "Small")
    for (const job of p.jobs) {
      const code = crc.get(
        (name === "Small" ? "U" : "S") +
          String(job.step).padStart(2, "0") +
          ".WAV",
      );
      assert.equal(crc32(c.files.get(job.path)), code);
    }
  save(name, c.files);
  const base = plan(src.x, { levels: "base" }).total,
    formatted = plan(src.x, { levels: "base", format }).total;
  console.log(
    name,
    format,
    levels,
    p.total,
    formatted - base,
    p.total - formatted,
    p.jobs.length,
    p.zones.length,
  );
  return { name, dir: name, reader: c.reader, x: c.result, files: c.files };
}
function run(
  bank,
  key,
  speed = 0,
  mode = 0,
  notes = 1,
  velocity = 99,
  rolling = 5,
) {
  const trace =
    speed === "SD" ? sd : [speed === "stall" ? 34000 : speed * 1000];
  const stall = speed === "stall" ? 8 : 0;
  const r = bank.reader.play(bank.x, {
    key,
    velocity,
    trace,
    mode,
    notes,
    stall,
    rolling,
  });
  const { pcm, marks, rate, ...metrics } = r;
  assert.equal(Object.keys(metrics).length, 19);
  for (let i = 0; i < pcm[0].length; i++) {
    mix[2 * i] = pcm[0][i];
    mix[2 * i + 1] = pcm[1][i];
  }
  r.crc = crc32(new Uint8Array(mix.buffer));
  cases.push(
    [
      bank.dir + "/" + bank.x.path,
      bank.x.ordinal,
      key,
      velocity,
      mode,
      notes,
      stall,
      rolling,
      trace.length,
      ...trace,
      ...Object.values(metrics),
      r.crc,
    ].join(" "),
  );
  return r;
}
console.log(
  "name format levels total_B format_delta_B pitch_delta_B WAVs zones",
);
const dusk = open("DuskSF", "Light.sf2", 2),
  loose = open("DuskDS", "Dusk.dspreset"),
  tide = open("Tide", "Tide.dspreset");
const prep = copy(dusk, "Dusk"),
  near = copy(dusk, "Nearest", "keep", "nearest"),
  denser = copy(dusk, "Dusk6", "keep", "dense"),
  one = copy(dusk, "Dusk12", "keep", "one"),
  slow = copy(dusk, "Dusk11", "slow"),
  stereo = copy(tide, "T24"),
  straight = copy(tide, "Straight", "16", "base"),
  t16 = copy(tide, "T16", "16"),
  dense = copy(tide, "Dense", "16", "dense"),
  small = copy(tide, "Small", "small"),
  mono = copy(tide, "Mono", "mono"),
  lower = copy(tide, "Rate", "rate"),
  compact = copy(tide, "Compact", "compact"),
  lantern = copy(open("LSF", "Light.sf2", 3), "Lantern"),
  layer = copy(open("SwitchSF", "Light.sf2", 1), "Switch");
const loopFiles = new Map([
  ["U00.WAV", small.files.get("Waves/Level01.wav")],
  [
    "Loop.dspreset",
    new TextEncoder().encode(
      '<DecentSampler><groups volume="-3dB" attack="0.003" release="0.070"><group><sample path="U00.WAV" rootNote="60" loNote="36" hiNote="90" end="2559" loopEnabled="true" loopStart="314" loopEnd="1778"/></group></groups></DecentSampler>',
    ),
  ],
]);
save("loop", loopFiles);
const lr = host(volume(loopFiles));
const loop = {
  reader: lr,
  x: lr.scan("Loop.dspreset"),
  name: "Resident",
  dir: "loop",
};
// Preservation checks include a release articulation, round robin, repeated
// windows, gain, fine pitch, pan, looping until release and velocity bounds.
const layers = open("Layers", "Layers.dspreset"),
  exported = copy(layers, "Articulation", "16");
assert.equal(exported.files.size, 10);
assert.equal(exported.x.zones.length, 12);
assert.throws(() => plan(reader.scan("Bad.dspreset")), /Mapping needs review/);
assert.throws(() => reader.scan("../Bad.dspreset"), /path/);
for (const key of [60, 61, 72, 73, 84]) {
  const a = run(layers, key, 0, 5),
    b = run(exported, key, 0, 5);
  assert.equal(a.attacks, 16);
  assert.equal(b.attacks, 16);
  assert.equal(b.releases, a.releases);
  assert(a.releases > 0 && !b.missing);
  for (const velocity of [79, 80]) {
    const b = run(exported, key, 0, 3, 1, velocity);
    assert(b.attacks === 2 && b.releases === 1 && b.ended && !b.missing);
  }
}
for (const v of [79, 80]) {
  let s = run(layer, 60, 0, 0, 1, v);
  assert.equal(s.attacks, v === 79 ? 1 : 2);
}
for (const b of [dusk, prep, near, denser]) {
  for (const k of [60, 61, 65, 66, 67, 72, 73, 77, 78, 79]) {
    const r = run(b, k, 0, 3);
    assert(r.ended && r.attacks === 1 && !r.missing);
  }
}
const isolated = volume(inputs);
let peakSlice = 0;
const bounded = host({
  ...isolated,
  read(p, at, n) {
    peakSlice = Math.max(peakSlice, n);
    return isolated.read(p, at, n);
  },
});
const selected = bounded.scan("Light.sf2", 2);
prepare(bounded, plan(selected), 300000);
assert.equal(peakSlice, 2048);
const other = copy(loose, "DuskDSCopy");
for (const [p, b] of other.files) assert.deepEqual(b, prep.files.get(p));
assert.deepEqual(
  Array.from(inputs.values(), (b) => crc32(b)),
  hashes,
);
console.log(
  "\n4 s solo. stall replaces refill 8 with 130 ms. SD replays the loaded R138 cold trace.",
);
console.log(
  "name key profile B/s setup_us warm_B first_frame refills new_B late_reads late_B gaps missing_voice_frames last_frame crc32",
);
function solo(bank, key, profile) {
  const r = run(bank, key, profile);
  assert.equal(r.attacks, 1);
  console.log(
    bank.name,
    key,
    profile,
    demand(bank.x.zones, key, 99),
    r.setup,
    r.preload,
    r.first,
    r.reads,
    r.bytes,
    r.late,
    r.lateBytes,
    r.starved,
    r.missing,
    r.last,
    r.crc.toString(16).padStart(8, "0"),
  );
  return r;
}
for (const key of [60, 72, 84]) {
  const zero = run(prep, key),
    original = run(dusk, key);
  assert(Math.abs(zero.last - original.last) <= 6);
  for (const a of [dusk, prep, loose, tide, stereo, straight, t16, small]) {
    for (const p of [0, 34, 68, "stall", "SD"]) {
      const r = solo(a, key, p);
      if (a === prep && p === 34) {
        assert.equal(r.crc, zero.crc);
        assert.equal(r.missing, 0);
      }
      if (a === dusk && key > 60 && p === 34) assert(r.missing > 0);
      if (a === small && p === 34) assert.equal(r.missing, 0);
    }
  }
  assert.equal(run(tide, key).crc, run(straight, key).crc);
  for (const a of [one, slow, dense, mono, lower, compact])
    for (const p of [34, 68]) solo(a, key, p);
}
console.log(
  "\nSplit sweep at 34 ms. Each count covers 37 individual notes 48 to 84.",
);
for (const a of [dusk, prep, near, denser, slow]) {
  const failures = [];
  for (let key = 48; key <= 84; key++) {
    const r = run(a, key, 34);
    if (r.starved) failures.push(key + "=" + r.starved);
    assert.equal(r.attacks, 1);
  }
  console.log(
    a.name,
    "clean",
    37 - failures.length,
    "missed blocks",
    failures.join(" ") || "none",
  );
  if (a === prep) assert.equal(failures.length, 0);
}
console.log(
  "\nPerformance name mode profile attacks peak refills bytes gaps lost_frames dropped stolen clipped crc32",
);
for (const a of [dusk, prep, tide, t16, small, lantern, layer]) {
  for (const mode of [1, 2, 3, 4, 5])
    for (const speed of [0, 34, "SD"]) {
      const r = run(a, 60, speed, mode, 3);
      console.log(
        a.name,
        mode,
        speed,
        r.attacks,
        r.peak,
        r.reads,
        r.bytes,
        r.starved,
        r.missing,
        r.dropped,
        r.steals,
        r.clipped,
        r.crc.toString(16),
      );
      if (mode === 3) {
        assert.equal(r.ended, 1);
        assert(r.attacks > 0);
      }
    }
}
console.log(
  "\nMatched board sweep. Each position is an independent 1..8-note run. + matches full stereo reference, x fails.",
);
console.log("name profile pattern0 pattern1 pattern2 pattern3");
for (const [a, patch] of [
  [tide, "Tide"],
  [straight, "Straight"],
  [t16, "Octaves"],
  [dense, "Dense"],
  [small, "Small"],
  [loop, "Loop"],
]) {
  for (const speed of [0, 34, 68, "stall", "SD"]) {
    const row = [];
    for (const mode of [6, 7, 8, 9]) {
      let mask = "";
      for (let n = 1; n <= (mode === 9 ? 1 : 8); n++) {
        const r = run(a, 60, speed, mode, n);
        const target = vectors.get(
          patch + ".dspreset " + (mode - 6) + " " + (mode === 9 ? 10 : n),
        );
        assert(target !== undefined);
        const clean =
          !r.starved &&
          !r.steals &&
          !r.dropped &&
          !r.clipped &&
          r.ended &&
          r.crc === target;
        mask += clean ? "+" : "x";
        if (!r.starved && r.ended) assert.equal(r.crc, target);
      }
      row.push(mask);
    }
    console.log(a.name, speed, ...row);
  }
}
console.log(
  "\nFixed 16 KiB cache. Bank rolling_pages warm_B C4_34ms_misses octave_chord_0ms_misses octave_chord_34ms_misses",
);
for (const a of [prep, denser, small, t16]) {
  for (const rolling of [3, 4, 5, 6, 7]) {
    const s = run(a, 60, 34, 0, 1, 99, rolling);
    const dry = run(a, 60, 0, 2, 3, 99, rolling),
      wet = run(a, 60, 34, 2, 3, 99, rolling);
    console.log(
      a.name,
      rolling,
      s.preload,
      s.starved,
      dry.starved,
      wet.starved,
    );
    if (a === prep && rolling === 7) assert(dry.starved === 0 && s.starved > 0);
  }
}
writeFileSync(folder + "/cases.txt", cases.join("\n") + "\n");
console.log("WASM cases", cases.length);
