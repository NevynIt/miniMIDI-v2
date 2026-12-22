import { readFileSync } from "node:fs";
import assert from "node:assert/strict";
import { MusicClient, line, parse } from "./client.mjs";
import { openMusicPort } from "./serial.mjs";
import factory from "../build-r118/console.js";
const module = await factory();
const cmd = module.cwrap("exchange", "string", ["string"]);
const lua = module.cwrap("compilePhrase", "string", ["string"]);
const example = readFileSync("r118/reed.lua", "utf8");
const vmCells = () => module.HEAPU8.slice(module._notes(), module._notes() + 64);
assert.equal(lua(example), "");
assert.equal(module._cost(0), 0);
const bytes = vmCells();
assert.deepEqual(
  [...bytes].filter((_, i) => !(i % 16)),
  [62, 65, 69, 69],
);
console.log("WASM Lua peak", module._cost(1), "B, returned", module._cost(0), "B");
for (const src of [
  "mm.note(0,66,33)\nwhile true do end",
  "mm.note(64,55,96)",
  "mm.note(3,60,8) mm.note(3,70,7)",
  "print(os)",
  "x".repeat(1025),
]) {
  assert(lua(src));
  assert.equal(module._cost(0), 0);
  assert(vmCells().every((v) => v === 0));
}
let result,
  count = 0,
  clocks = 0;
for (const row of readFileSync("r118/results/transcript.txt", "utf8").trimEnd().split("\n")) {
  const [op, ...rest] = row.trim().split(/ +/);
  if (op === ">") result = cmd(rest[0] + "\n");
  else if (op === "<" || op === "x") {
    assert.equal(result, rest[0] + "\n");
    count++;
  } else if (op.startsWith("@")) {
    const step = op.slice(1);
    if (step === "+" || step === "-") module._connected(step === "+");
    else if (step.startsWith("v")) module._grants(+step.slice(1));
    else for (let j = +step; j > 0; j -= 50) module._advance(Math.min(j, 50));
    const a = Array.from({ length: 7 }, (_, i) => module._meter(i) >>> 0);
    a[5] = a[5].toString(16).padStart(8, "0");
    assert.equal(a.join(" "), rest.join(" "));
    clocks++;
  }
}
console.log("Native and WASM match", count, "responses and", clocks, "clock/PCM checkpoints");
module._resetBand();
function fakePort(drop = false) {
  let read;
  const calls = [];
  return {
    calls,
    readable: new ReadableStream({
      start(c) {
        read = c;
      },
    }),
    writable: new WritableStream({
      write(a) {
        let tx = new TextDecoder().decode(a);
        calls.push(tx);
        const rx = cmd(tx);
        if (drop && tx[2] === "C") return;
        for (const byte of new TextEncoder().encode(rx)) read.enqueue(new Uint8Array([byte]));
      },
    }),
    async open() {},
    async setSignals(s) {
      assert(s.dataTerminalReady);
      module._connected(true);
    },
    async close() {
      module._connected(false);
    },
  };
}
const dev = fakePort(true),
  wire = await openMusicPort(dev, 50);
const c = new MusicClient(wire.exchange);
await assert.rejects(wire.exchange("BOOTSEL\n"), /musical/);
assert.equal(dev.calls.length, 0);
const hello = await c.hello();
assert.equal(hello.length, 32);
await assert.rejects(c.upload(2, 0, bytes, 1, 100), /timeout/);
await wire.close();
assert(wire.closed);
module._advance(50);
module._advance(50);
const next = fakePort(),
  link = await openMusicPort(next),
  reader = new MusicClient(link.exchange);
assert.equal((await reader.reconcile(c.pending)).status, "applied");
assert.deepEqual(
  next.calls.map((v) => v[2]),
  ["H", "R", "Q"],
);
assert.equal(dev.calls.filter((v) => v[2] === "C").length, 1);
await reader.set(2, "tone", 75, 2);
assert.equal((await reader.reconcile(c.pending)).status, "unknown");
await link.close();
const raw = cmd(line("H", 8, []));
assert.throws(() => parse(raw, "H", 7));
const after = await openMusicPort(fakePort());
const response = await after.exchange(line("H", 17, []));
assert.throws(() => parse(response.slice(0, -4) + "ABC\n", "H", 17));
await after.close();
console.log(
  "Fragmented serial, lost acknowledgement, timeout, fresh session, supersession, damaged reply passed",
);
