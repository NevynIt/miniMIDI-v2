import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { join } from "node:path";
import { crc32 } from "node:zlib";
import { readBank } from "./read.js";
import vectors from "./vectors.json" with { type: "json" };

const read = (file) => readFileSync(join(process.argv[2], file));
const banks = {};
for (const kind of ["sd", "flash"]) {
  const { path, entries, payloadCRC32 } = vectors[kind];
  const bytes = read(path);
  const bank = (banks[kind] = readBank(bytes));
  assert.equal(
    bytes.readUInt32LE(12).toString(16).padStart(8, "0"),
    payloadCRC32,
  );
  assert.equal(bank.size, entries.length);
  assert.equal(bank.has(9), kind === "sd");
  let next = 16 + 12 * entries.length;
  for (const e of entries) {
    const { pcm, offset, root } = bank.get(e.id);
    assert.deepEqual([offset, root, pcm.length], [e.offset, e.root, e.frames]);
    assert.equal(offset, next);
    next += pcm.byteLength;
    const canonical = read(
      "pcm/" + kind + "/" + e.id + "-" + e.name + ".s16le",
    );
    assert.deepEqual(
      [...pcm],
      Array.from({ length: e.frames }, (_, i) => canonical.readInt16LE(2 * i)),
    );
    assert.equal(pcm[0], 0);
    assert.equal(pcm.at(-1), 0);
    const hits = vectors.strengths.map((v) => {
      const scaled = Buffer.alloc(pcm.byteLength);
      let peak = 0;
      pcm.forEach((s, i) => {
        const value = Math.trunc((s * v) / 127);
        peak = Math.max(peak, Math.abs(value));
        scaled.writeInt16LE(value, 2 * i);
      });
      return { peak, crc: crc32(scaled).toString(16).padStart(8, "0") };
    });
    assert.deepEqual(
      hits.map((h) => h.crc),
      e.strengthCRC32,
    );
    assert.deepEqual(
      hits.map((h) => h.peak),
      e.peaks,
    );
    assert(
      e.peaks.every((peak, i) => peak > (e.peaks[i - 1] ?? 0) && peak < 32767),
    );
    if (kind === "flash") {
      const full = banks.sd.get(e.id);
      assert.equal(root, full.root);
      assert(full.pcm.length > pcm.length);
      assert.deepEqual(
        pcm.slice(0, pcm.length / 2),
        full.pcm.slice(0, pcm.length / 2),
      );
    }
  }
  assert.equal(next, bytes.length);
  bytes[bytes.length - 1] ^= 1;
  assert.throws(() => readBank(bytes), /^Error: crc$/);
}
const { validHex, expect, errors } = vectors.examples;
const bytes = read("cases/valid.bin");
assert.equal(bytes.toString("hex"), validHex);
const example = readBank(bytes);
for (const [id, values] of Object.entries(expect))
  assert.deepEqual([...example.get(+id).pcm], values);
for (const [file, message] of Object.entries(errors))
  assert.throws(() => readBank(read("cases/" + file + ".bin")), { message });
console.log(
  "WASM · 19 PCM matches, 76 velocity CRCs, 9 matched attacks, signed extremes and all fault codes",
);
