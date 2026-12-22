import { readFileSync } from "node:fs";
import assert from "node:assert/strict";
import factory from "../build-r129/motion.js";
const a = await factory();
const read = (i) => a._readState(i) >>> 0;
const pcm = readFileSync("build-r129/demo.pcm");
const trace = readFileSync("r129/results/trace.csv", "utf8").trim().split("\n").slice(1);
const hex = (i) => read(i).toString(16).padStart(8, "0");
const fromWeb = () => a.HEAPU8.slice(a._download(), a._download() + 64);
const start = fromWeb();
a._start(0);
function until(f, match = false) {
  while (read(0) < f) {
    const n = Math.min((f - read(0)) / 48, 25);
    assert(Number.isInteger(n));
    const offset = read(0) * 4;
    const ptr = a._chunk(n);
    assert(ptr);
    if (match)
      assert(
        Buffer.from(a.HEAP16.buffer, ptr, n * 192).equals(pcm.subarray(offset, offset + n * 192)),
        "sample mismatch at " + offset / 4,
      );
  }
  assert.equal(read(0), f);
}
for (const row of trace) {
  const f = Number(row.split(",")[0]);
  until(f + 48, true);
  const fields = [
    f,
    1 + Math.floor(f / 192000),
    Math.floor(f / 6000) % 32,
    "ABCDE"[read(10)],
    ...[1, 2, 15, 3, 4, 5, 6, 7, 17, 8, 9].map(read),
    hex(12),
    hex(11),
  ];
  assert.equal(fields.join(","), row);
}
until(7 * 192000, true);
assert.equal(hex(11), "5bbd9e09");
assert.equal(read(14), 0);
console.log(
  trace.length,
  "native/WASM trace rows and",
  pcm.length / 4,
  "stereo frames exact. PCM",
  hex(11),
);
a._stopNow();
assert.equal(read(18), 0);
a._rehearse(600000);
assert.deepEqual([read(1), read(2), read(3)], [44, 57, 2]);
a._rehearse(806400);
assert.deepEqual([read(1), read(2), read(5), read(7), read(8)], [44, 106, 0, 0, 1]);
a._stopNow();
const write = a._command;
for (const frame of [0, 24000]) {
  a._start(1);
  until(frame);
  write(5, 1);
  until(frame + 960);
  assert.equal(read(17), 1);
  until(frame + 1008);
  assert.equal(read(8), 1);
  write(5, 0);
  until(frame + 1056);
  assert.deepEqual([read(8), read(17)], [0, 0]);
  a._stopNow();
}
a._start(1);
write(0, -7);
write(1, 8);
until(24000);
write(0, 10);
write(5, 1);
until(38400);
assert.equal(read(8), 1);
write(4, 0);
assert.equal(read(7), 0);
assert.equal(read(5), 0);
assert.equal(read(8), 1);
write(5, 0);
until(192048);
assert.equal(read(8), 0);
assert.equal(read(10), 3);
assert.deepEqual(fromWeb(), start);
a._stopNow();
a._start(1);
write(0, -6);
write(1, 10);
until(24000);
write(0, 2);
write(0, 3);
until(186000);
write(1, -2);
until(192048);
assert.deepEqual([read(1), read(2), read(10), read(16)], [56, 102, 3, 1]);
const learned = fromWeb();
assert.equal(learned.length, 64);
assert.equal(learned[4], 71);
assert.equal(learned[63], 96);
assert.equal(learned.filter((x) => x !== 255).length, 4);
until(216000);
write(0, 1);
until(216048);
assert.deepEqual([read(1), read(3)], [59, 2]);
write(3, 0);
write(2, 1);
until(384048);
assert.deepEqual([read(2), read(3), read(4)], [96, 3, 1]);
a._stopNow();
a._start(3);
until(48);
assert.equal(read(10), 0);
assert.equal(read(1), 56);
a._stopNow();
a._start(2);
until(48);
assert.equal(read(10), 3);
assert.equal(read(1), 56);
a._stopNow();
a._restoreClip();
assert.deepEqual(fromWeb(), start);
console.log(
  "Live two-bar capture, overwrite, disconnect, sustained D4, slot A and D, reverse, same-step takeover, recall and export passed.",
);
