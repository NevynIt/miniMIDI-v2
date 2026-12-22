import assert from "node:assert/strict";
import { volume, host } from "./host.js";
import { plan, prepare } from "./prepare.js";
import { originals } from "./sources.js";
import { wav, frameSize } from "./filter.js";
const files = originals();
const probe = { frames: 144000, bits: 24, channels: 2, rate: 48000 };
const b = wav(probe),
  d = new DataView(b.buffer);
for (let i = 0; i < probe.frames; i++) {
  const t = (2 * Math.PI * i) / probe.rate;
  for (let c = 0; c < 2; c++) {
    const v = Math.round(
      2000000 * (Math.sin(t * (c ? 1500 : 1000)) + Math.sin(t * 15500)),
    );
    const at = 44 + (i * 2 + c) * 3;
    d.setUint8(at, v);
    d.setInt16(at + 1, v >> 8, true);
  }
}
files.set("Test.wav", b);
files.set(
  "Test.dspreset",
  new TextEncoder().encode(
    '<DecentSampler><groups><group><sample path="Test.wav" rootNote="60" loNote="48" hiNote="84"/></group></groups></DecentSampler>',
  ),
);
const reader = host(volume(files));
const db = (r) => 20 * Math.log10(Math.max(1e-12, r));
function stream(files, z, channel) {
  const a = files.get(z.path),
    d = new DataView(a.buffer, a.byteOffset);
  return (i) => {
    const at = z.offset + frameSize(z) * i + channel * (z.bits / 8);
    return z.bits === 16
      ? d.getInt16(at, true) / 32768
      : (d.getInt16(at + 1, true) * 256 + d.getUint8(at)) / 8388608;
  };
}
// Independent double-precision brick-wall approximation, four-term
// Blackman-Harris, 192 zero crossings each side, no shared filter tables.
function compare(original, copy, factor, c) {
  const raw = stream(files, original, c),
    y = stream(copy.files, copy.result.zones[Math.log2(factor)], c);
  const radius = 192 * factor,
    coeff = new Float64Array(2 * radius + 1);
  let norm = 0;
  for (let j = -radius; j <= radius; j++) {
    const a = (Math.PI * j) / radius,
      t = (Math.PI * j) / factor;
    const w =
      0.35875 +
      0.48829 * Math.cos(a) +
      0.14128 * Math.cos(2 * a) +
      0.01168 * Math.cos(3 * a);
    norm += coeff[radius + j] = w * (t ? Math.sin(t) / t : 1);
  }
  let ref = 0,
    error = 0,
    skip = 0;
  for (let j = 256; j < 4352; j++) {
    let x = 0;
    for (let k = 0; k < coeff.length; k++)
      x += raw(j * factor + k - radius) * coeff[k];
    x /= norm;
    ref += x * x;
    error += (x - y(j)) ** 2;
    skip += (x - raw(j * factor)) ** 2;
  }
  return [db(Math.sqrt(ref / error)), db(Math.sqrt(ref / skip))];
}
function amplitude({ pcm }, hz) {
  let a = 0,
    b = 0;
  for (let j = 4800; j < 28800; j++) {
    const t = (j * hz * 2 * Math.PI) / 48000;
    a += pcm[0][j] * Math.cos(t);
    b += pcm[0][j] * Math.sin(t);
  }
  return Math.hypot(a, b) / 12000;
}
function play(source, key) {
  return source.reader.play(source.result, { key, trace: [0] });
}
const old = (x) => ({ reader, result: x });
const build = (x, format, levels = "octaves") =>
  prepare(reader, plan(x, { format, levels }), 5000000);
console.log(
  "First 4096 interior output frames vs independent sinc. SNR dB, higher is closer.",
);
console.log("sample pitch channel filtered_dB skip_dB");
for (const [path, format] of [
  ["Dusk.dspreset", "keep"],
  ["Tide.dspreset", "keep"],
  ["Tide.dspreset", "16"],
  ["Test.dspreset", "16"],
]) {
  const x = reader.scan(path),
    copy = build(x, format);
  for (const factor of [2, 4])
    for (let c = 0; c < x.zones[0].channels; c++) {
      const [snr, skip] = compare(x.zones[0], copy, factor, c);
      console.log(path, format, factor, c, snr.toFixed(2), skip.toFixed(2));
      assert(snr > 38);
    }
}
const dusk = reader.scan("Dusk.dspreset"),
  du = build(dusk, "keep");
console.log(
  "Dusk key first last first_prepared last_prepared level_change_dB pitch_error_cents",
);
for (const key of [60, 61, 72, 73, 84]) {
  const a = play(old(dusk), key),
    b = play(du, key),
    hz = 261.626 * 2 ** ((key - 60) / 12);
  const change = db(amplitude(b, hz) / amplitude(a, hz));
  let best = -1,
    shift = 0;
  for (let s = -30; s <= 30; s++) {
    const amp = amplitude(b, hz * 2 ** (s / 12000));
    if (amp > best) {
      best = amp;
      shift = s / 10;
    }
  }
  console.log(
    key,
    a.first,
    a.last,
    b.first,
    b.last,
    change.toFixed(3),
    shift.toFixed(1),
  );
  assert(
    Math.abs(shift) < 2 &&
      Math.abs(change) < 0.25 &&
      Math.abs(a.last - b.last) < 12,
  );
}
const x = reader.scan("Test.dspreset"),
  plain = old(x),
  up = build(x, "16"),
  close = build(x, "16", "dense"),
  nearest = build(x, "16", "nearest");
console.log(
  "R134 alias test. 15500 Hz component relative to the 1 kHz component, dB.",
);
console.log("key measured_Hz original octave dense nearest");
for (const key of [61, 72, 84]) {
  const ratio = 2 ** ((key - 60) / 12),
    hz = key === 72 ? 17000 : key === 84 ? 14000 : 15500 * ratio;
  const levels = [plain, up, close, nearest].map((source) => {
    const r = play(source, key);
    assert.equal(r.starved, 0);
    return db(amplitude(r, hz) / amplitude(r, 1000 * ratio));
  });
  assert(Math.abs(levels[0]) < 4 && levels[1] < -52);
  console.log(key, Math.round(hz), ...levels.map((n) => n.toFixed(2)));
}
