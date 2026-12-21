// MIT · Copyright (c) 2026 NevynIt. No file picker, card or library input.
import assert from "node:assert/strict";
import { crc32 } from "node:zlib";
import { originals } from "../r46/originals.js";
import manifest from "../r46/manifest.json" with { type: "json" };

export const rate = 24000;
export const strengths = [32, 64, 96, 127];
export const tuningQ7 = [128, 93, 158, 112, 188, 78, 144, 211];
const sine = (cycles) => Math.sin(2 * Math.PI * cycles);
const ring = (hz, t, decay) => sine(hz * t) * Math.exp(-decay * t);

// Only the two known R46 RIFF layouts. Verify the complete originals before
// extracting the waveform. Interpolate 147:160 in time, retaining pitch.
function source(files, name, chunk = "data") {
  const b = Buffer.from(files[name]);
  const ref = manifest.files.find((f) => f.path === name);
  assert.equal(b.length, ref.bytes);
  assert.equal(crc32(b).toString(16).padStart(8, "0"), ref.crc32);
  const offset = b.indexOf(chunk);
  assert.equal(offset, chunk === "smpl" ? 80 : 36);
  const frames = b.readUInt32LE(offset + 4) / 2;
  return (i) => {
    const n = Math.floor((i * 147) / 160);
    assert(n + 1 < frames);
    const p = offset + 8 + n * 2;
    const a = b.readInt16LE(p),
      b1 = b.readInt16LE(p + 2);
    return a + ((b1 - a) * ((i * 147) % 160)) / 160;
  };
}

function voices() {
  const files = originals();
  const drum = (name) => source(files, "Kit/Hits/" + name + ".wav");
  const ride = drum("Ride"),
    open = drum("Open"),
    clap = drum("Clap");
  // Role order from APC Live kit.lua. Rim, bell and wood are new struck
  // resonators. The crash layers two R46 metals. Durations are in ms.
  return [
    // Name, root, SD, flash, peak, oscillator or source.
    ["kick", 36, 176, 56, 11776, drum("Kick")],
    ["snare", 37, 112, 36, 9728, drum("Snare")],
    ["hat", 38, 56, 24, 6656, drum("Hat")],
    [
      "rim",
      39,
      72,
      24,
      8192,
      (i, t) =>
        9200 * ring(730, t, 65) +
        5800 * ring(1810, t, 120) +
        clap(i) * Math.exp(-300 * t),
    ],
    ["tom", 40, 144, 40, 9984, drum("Low")],
    [
      "bell",
      41,
      132,
      36,
      7680,
      (_, t) =>
        ring(545, t, 18) + 0.74 * ring(833, t, 22) + 0.28 * ring(2220, t, 57),
    ],
    [
      "wood",
      42,
      80,
      24,
      8192,
      (_, t) =>
        ring(1040, t, 46) +
        0.48 * ring(1738, t, 90) +
        0.18 * ring(4020, t, 190),
    ],
    [
      "crash",
      43,
      172,
      40,
      7424,
      (i, t) =>
        ride(i) + 0.53 * open(Math.floor(i * 1.14)) + 950 * ring(2933, t, 26),
    ],
    ["Reed", 60, 168, 56, 9216, source(files, "Keys/Reed.sf2", "smpl")],
    ["Halo", 72, 232, 0, 8960, source(files, "Bells/Chime.wav")],
  ];
}

// Both cuts share the exact same attack. Smoothly taper only the tail of
// each cut, then quantize to signed little-endian 16-bit samples.
export function sounds() {
  return voices().map(([name, root, sdMs, flashMs, peak, sample], id) => {
    const raw = Float64Array.from(
      { length: sdMs * 24 },
      (_, i) => sample(i, i / rate) * Math.min(1, i / 12),
    );
    const scale = peak / Math.max(...raw.map(Math.abs));
    function cut(ms) {
      const n = ms * 24;
      const bytes = Buffer.alloc(2 * n);
      for (let i = 0; i < n; i++) {
        const x = Math.min(1, (n - 1 - i) / (n * 0.32));
        const value = raw[i] * scale * x * x * (3 - 2 * x);
        bytes.writeInt16LE(Math.round(value), 2 * i);
      }
      return bytes;
    }
    return { name, id, root, sd: cut(sdMs), flash: cut(flashMs) };
  });
}
