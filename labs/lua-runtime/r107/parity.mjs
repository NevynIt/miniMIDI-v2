import { readFileSync } from "node:fs";
import assert from "node:assert/strict";
import factory from "../build-r107/afterglow.js";
const api = await factory();
const { _loadSet: load, _meter: m, _head: head, _cell: cell, _gesture: send } = api;
for (const [file, mode, attacks, gap, bank] of [
  ["show", 1, 151, 0, 1],
  ["show", 2, 151, 0, 1],
  ["blank", 3, 189, 38, 1],
  ["stock", 0, 155, 0, 1],
  ["synth", 1, 151, 0, 0],
]) {
  const pcm = readFileSync("build-r107/" + file + ".pcm");
  const second = +(mode !== 0);
  assert.equal(pcm.length, 768000 * 4);
  assert.equal(load(second, bank), second);
  assert.equal(m(5), 0);
  if (second) {
    assert.equal(cell(0, 1, 4, 2), 62 + (32 << 8));
    assert.equal(cell(2, 1, 0, 0), 0);
  }
  api._playSet(mode);
  for (let block = 0; block < 16000; block += 25) {
    const p = api._chunk(25);
    assert(p);
    const start = block * 192;
    const wave = Buffer.from(api.HEAP16.buffer, p, 25 * 192);
    assert(wave.equals(pcm.subarray(start, start + wave.length)), file + " at frame " + block * 48);
    if (!second) continue;
    if (block === 4000) {
      assert.equal(head(2, 0), 0);
      assert.equal(head(1, 0), 1);
      assert.equal(m(9), 1);
    }
    if (block === 4250) assert.equal(m(9), 2);
    if (block === 4750) assert.equal(m(9), 0);
    if (block === 8000) for (const t of [0, 1]) assert.equal(head(t, 0), gap ? 1 : -1);
    if (block === 12000) for (const t of [0, 1]) assert.equal(head(t, 0), 3);
  }
  assert.equal(m(1), attacks);
  assert.equal(m(2), gap);
  assert.equal(m(4), 0);
  console.log(
    mode === 2 ? "hand" : file,
    "768000 stereo frames exact,",
    attacks,
    "attacks,",
    gap,
    "in break,",
    (m(3) >>> 0).toString(16),
  );
  const tail = api._chunk(25) / 2;
  assert.equal(m(5), 0);
  assert(api.HEAP16.subarray(tail, tail + 2400).every((x) => !x));
}
load(1, 1);
api._playSet(4);
const advance = () => api._chunk(25);
advance();
send(1, 1);
send(6, 1);
send(7, 1);
advance();
assert.equal(m(9), 1);
send(6, 0);
advance();
assert.equal(m(9), 2);
send(7, 0);
advance();
assert.equal(m(9), 0);
while (m(0) <= 96000) advance();
assert.equal(head(0, 0), 1);
assert.equal(head(2, 0), 0);
send(2, 1);
send(4, 1);
send(5, 1);
while (m(0) <= 192000) advance();
assert.equal(head(0, 0), -1);
assert.equal(head(1, 0), -1);
send(3, 1);
while (m(0) <= 288000) advance();
assert.equal(head(0, 0), 3);
assert.equal(head(1, 0), 3);
api._stopSet();
assert.equal(m(5), 0);
console.log("Live B, held D4, pedal, C plus two Clip Stops, D and Stop passed.");
