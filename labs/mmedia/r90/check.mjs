import assert from "node:assert/strict";
import { lstatSync, mkdtempSync, readFileSync, writeFileSync } from "node:fs";
import { join, resolve } from "node:path";
import { spawnSync } from "node:child_process";
import { bundle, local, write } from "./pack.mjs";
import {
  cardFile,
  keys,
  manifest,
  openInstrument,
  pageFile,
  probe,
} from "./instrument.js";
import { volume } from "./volume.js";
import reference from "./manifest.json" with { type: "json" };
import events from "../r46/events.json" with { type: "json" };
import { sampler } from "../r46/render.js";
import { fill } from "../src/sampler.js";

const scratch = resolve(process.argv[2]);
const run = () =>
  assert(
    !lstatSync("/tmp/minimidi-watch-20261219/STOP", { throwIfNoEntry: false }),
    "STOP",
  );
run();
const files = await bundle();
assert.deepEqual(
  files.get(manifest),
  new Uint8Array(readFileSync(new URL(manifest, import.meta.url))),
);
const card = await volume(files);
const reopen = async () => {
  card.mount();
  const next = await openInstrument(card.read, reference);
  assert.equal(card.writes, 0);
  return next;
};
const input =
  events
    .filter(([frame, track]) => !track && frame < 184320)
    .map(([f, , s, a, b]) => [f, s, a, b].join(" "))
    .join("\n") + "\n";
const encode = (x) => new TextEncoder().encode(JSON.stringify(x) + "\n");
const evidence = {
  rate: 48000,
  frames: 184320,
  block: 64,
  attacks: 8,
  nativeEqualsWasm: [],
  rejected: [],
};
const nativeTimes = [];
async function compare(unit, step) {
  run();
  const { pcm, state, peak, crc32 } = await probe(unit);
  const root = join(mkdtempSync(join(scratch, "case-")), card.root);
  const rows = new Map(
    [...files.keys()]
      .map((path) => [path, card.read(path)])
      .filter(([, v]) => v),
  );
  write(root, rows);
  const disk = await openInstrument(local(root), reference);
  assert.deepEqual(disk.snapshot(), state);
  const expected = Buffer.from(pcm.buffer);
  // Execute only the lab-generated fixture. No user programs or files.
  const args = [state.revision, ...keys.map((k) => state[k])].map(String);
  for (let i = 0; i < 5; i++) {
    const native = spawnSync(join(scratch, "replay"), args, {
      cwd: root,
      input,
    });
    assert.equal(native.status, 0, native.stderr?.toString());
    assert.equal(native.stdout.length, expected.length);
    assert.ok(native.stdout.equals(expected), "Native and browser PCM differ");
    const us = Number(native.stderr.toString().trim());
    assert(us > 0);
    nativeTimes.push(us);
  }
  evidence.nativeEqualsWasm.push({
    step,
    folder: card.root,
    editor: unit.fallback || "EDITOR.HTM",
    state,
    peak,
    crc32,
  });
  console.log(step, crc32, peak);
  return crc32;
}

let unit = await reopen();
const original = await compare(unit, "default");
assert.equal(original, "38df0953");
const save = async () => {
  const state = unit.snapshot();
  card.write(cardFile, unit.save());
  unit = await reopen();
  assert.deepEqual(unit.snapshot(), state);
};
assert(unit.edit({ rev: 1, key: "heat", value: 92 }));
assert(!unit.edit({ rev: 1, key: "tone", value: 111 }));
assert(!unit.edit({ rev: 2, key: "level", value: 128 }));
await save();
assert.notEqual(await compare(unit, "drive from page"), original);
for (const message of [
  [0, 176, 49, 1],
  [0, 176, 64, 127],
  [1, 176, 55, 1],
  [1, 176, 49, 64],
  [1, 144, 49, 1],
]) {
  assert(!unit.panel(...message));
}
assert(unit.panel(1, 176, 49, 1));
await save();
const apc = await compare(unit, "tone from APC");
card.move("NIGHT KEYS");
unit = await reopen();
assert.equal((await probe(unit)).crc32, apc);
card.remove(pageFile);
unit = await reopen();
assert.equal(unit.page, null);
assert.equal(unit.fallback, "Missing EDITOR.HTM");
assert.equal((await probe(unit)).crc32, apc);
assert(unit.edit({ rev: 3, key: "level", value: 81 }));
await save();
const expectedState = {
  id: "reed",
  version: 1,
  revision: 4,
  heat: 92,
  tone: 48,
  level: 81,
};
assert.deepEqual(unit.snapshot(), expectedState);
const edited = await compare(unit, "level from fallback");
assert.equal(
  new Set(evidence.nativeEqualsWasm.map((row) => row.crc32)).size,
  4,
);
writeFileSync(join(scratch, "state.json"), unit.save());
function damaged(name) {
  const b = files.get(name).slice();
  b[b.length >> 1] ^= 1;
  return b;
}
card.write(pageFile, damaged(pageFile));
unit = await reopen();
assert.equal(unit.fallback, "Changed EDITOR.HTM");
assert.equal(unit.page, null);
assert.equal((await probe(unit)).crc32, edited);
card.write(pageFile, files.get(pageFile));
unit = await reopen();
assert(unit.page && !unit.fallback);
assert.equal(await compare(unit, "restored page"), edited);

async function reject(name, bytes, reason) {
  const keep = card.read(name);
  if (bytes) card.write(name, bytes);
  else card.remove(name);
  const reads = [];
  await assert.rejects(
    async () => {
      unit = await openInstrument((path) => {
        reads.push(path);
        return card.read(path);
      }, reference);
    },
    (err) => {
      assert.match(err.message, reason);
      evidence.rejected.push({ file: name, reason: err.message });
      return true;
    },
  );
  if (name === manifest) assert.deepEqual(reads, [manifest]);
  assert.deepEqual(unit.snapshot(), expectedState);
  assert.equal((await probe(unit)).crc32, edited);
  card.write(name, keep);
}
for (const { path, optional } of Object.values(reference.assets)) {
  if (!optional) await reject(path, damaged(path), /Changed/);
}
await reject("Keys/Reed.sf2", null, /Missing/);
await reject(manifest, encode({ ...reference, version: 2 }), /Unsupported/);
for (const badPath of [
  "../Reed.sf2",
  "/Reed.sf2",
  "Keys\\Reed.sf2",
  "C:/Reed.sf2",
  "Keys//Reed.sf2",
]) {
  const bad = structuredClone(reference);
  bad.assets.sample.path = badPath;
  await reject(manifest, encode(bad), /relative path/);
}
for (const patch of [
  { id: "other" },
  { version: 2 },
  { heat: -1 },
  { tone: 128 },
  { level: 0.2 },
  { revision: 0 },
])
  await reject(cardFile, encode({ ...expectedState, ...patch }), /state/);
unit = await reopen();
assert(unit.edit({ rev: 4, preset: 0 }));
assert.equal(unit.snapshot().heat, 15);
assert(unit.panel(1, 176, 48, 127));
assert.equal(unit.snapshot().heat, 14);
assert(unit.edit({ rev: 6, preset: 2 }));
await save();
await compare(unit, "Brass preset");
// Relative steps clamp at both ends. Neither a boundary nor a repeated
// absolute value advances a revision.
for (const value of [0, 127]) {
  assert(unit.edit({ rev: unit.snapshot().revision, key: "heat", value }));
  const state = unit.snapshot();
  assert(unit.panel(1, 176, 48, value === 0 ? 127 : 1));
  assert(unit.edit({ rev: state.revision, key: "heat", value }));
  assert.deepEqual(unit.snapshot(), state);
}

const saveResult = (name, value) =>
  writeFileSync(
    join(scratch, name + ".json"),
    JSON.stringify(value, null, 2) + "\n",
  );
saveResult("replay", evidence);
function stats(samples) {
  const sorted = samples.slice().sort((a, b) => a - b);
  const q = (n) => sorted[Math.ceil(n * sorted.length) - 1];
  return { runs: sorted.length, median: q(0.5), p95: q(0.95), max: q(1) };
}
const costs = {
  host: process.platform + " " + process.arch,
  node: process.version,
  unit: "microseconds",
  nativeSetup: stats(nativeTimes),
};
for (const edition of ["full", "minimal"]) {
  const set = new Map(files);
  if (edition === "minimal") set.delete(pageFile);
  const fs = await volume(set);
  const open = [],
    first = [];
  const us = (t) => Math.round((performance.now() - t) * 1000);
  const counts = new Set();
  for (let i = -5; i < 51; i++) {
    run();
    const t = performance.now();
    fs.mount();
    const unit = await openInstrument(fs.read, reference);
    const loaded = us(t);
    const vm = await sampler(unit.pack);
    const state = unit.snapshot();
    for (const { key, effectCC } of unit.layout.knobs)
      vm.send(176, effectCC, state[key]);
    vm.send(192, 0, 0);
    vm.send(144, 50, 74);
    await fill(vm, unit.pack);
    const ptr = vm.render(true);
    const block = us(t);
    assert(new Int16Array(vm.memory.buffer, ptr, 64).some((x) => x !== 0));
    assert.equal(fs.writes, 0);
    counts.add(fs.reads);
    if (i >= 0) {
      open.push(loaded);
      first.push(block);
    }
  }
  assert.equal(counts.size, 1);
  const lengths = Array.from(set.values(), (v) => v.length);
  costs[edition] = {
    files: set.size,
    bytes: lengths.reduce((a, b) => a + b),
    fileAllocation: lengths.reduce((a, b) => a + 1024 * Math.ceil(b / 1024), 0),
    sectorsRead: [...counts][0],
    sectorsWritten: 0,
    mountAndOpen: stats(open),
    throughFirstBlock: stats(first),
  };
}
console.log(costs);
saveResult("cost", costs);
