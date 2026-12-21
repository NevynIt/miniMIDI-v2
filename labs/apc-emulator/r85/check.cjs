const assert = require("node:assert/strict");
const trial = require("../web/r85/trial.js");
const data = require("../build/r85/cases.json");

(async () => {
  const wasm = await trial();
  const run = wasm.cwrap("exchange", "string", ["string"]);
  let steps = 0;
  for (const { id, events } of data) {
    for (const { cmd, expected } of events) {
      assert.equal(run(cmd), expected, id + " " + cmd);
      steps++;
    }
  }
  for (const cmd of ["R 3 0 0", "R 2 10 0", "M 100 2 144 71 127", "T -1", "M 100 1 255 3 3"])
    assert.equal(run(cmd), "ERR");
  console.log(data.length + " cases · " + steps + " native/WASM state and feedback matches");
})();
