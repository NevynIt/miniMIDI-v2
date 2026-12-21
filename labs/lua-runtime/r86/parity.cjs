"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const fixture = require("../build-r86/r68/replay.json");
const input = fs.readFileSync("r86/results/midi.csv", "utf8").trim()
  .split("\n").slice(1).map(row => row.split(",").map(Number));

async function replay() {
  const m = await require("../build-r86/wasm/surfaces.js")({noInitialRun: true});
  const read = m.cwrap("readout", "string", []);
  const state = () => JSON.parse(read());
  // Reuse R68's same-panel chord. Only the destination changes, Patterns to Space.
  const test = fixture.cases.find(c => c.name === "B / Shift first / 0 ms / trigger up first");
  assert(m._fresh(1));
  const advanceTo = ms => m._advance(ms * 48 / 64 - state().block, 0);
  for (const [index, e] of test.events.entries()) {
    advanceTo(e.atMs);
    if (!e.bytes) continue;
    const [status, key, value] = e.bytes;
    m._eventMidi(e.portId, status, key === 35 ? 25 : key, value);
    if (index + 1 === test.checkpoints[0].after) {
      assert.equal(state().choosing, 1);
      assert.equal(state().keys, 1);
    }
    if (key === 35) {
      assert.equal(state().page, status === 128 ? 1 : 0);
      assert.equal(state().keys, 1);
    }
  }
  advanceTo(test.checkpoints[1].atMs);
  assert.equal(state().keys + state().choosing, 0);
  assert.equal(state().page, 1);
  // Feed the published rows from outside the instrument in stable file order.
  for (let profile = 0; profile <= 4; profile++) {
    assert(m._fresh(profile));
    let n = 0;
    for (let block = 0; block < 3600; block++) {
      while (n < input.length && input[n][0] === block * 64) {
        m._eventMidi(...input[n++].slice(1));
      }
      m._advance(1, 0);
    }
    const s = state();
    assert.equal(n, 1884);
    assert.equal(s.hash, "739dbc3c");
    assert.equal(s.nonzero, 3600);
    assert.equal(s.keys + s.faults, 0);
    assert.equal(s.switches, 12);
    assert.equal(s.revision, 1428);
    assert.equal(s.calls, profile >= 3 ? 1044 : 0);
    assert.equal(s.heap === 0, profile < 2);
    m._closePage(0);
    m._closePage(1);
    assert.equal(state().heap + state().contexts, 0);
  }
  console.log("R68 picker and published MIDI matched all five R86 WebAssembly policies.");
}
replay().catch(error => {console.error(error); process.exitCode = 1;});
