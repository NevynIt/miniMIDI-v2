const assert = require("node:assert/strict");
const { spawnSync } = require("node:child_process");
const load = require("../build/model.js");
load()
  .then((m) => {
    const model = m.cwrap("profile", "string", ["number", "number", ...Array(7).fill("string")]);
    for (let ports = 1; ports <= 6; ++ports)
      for (const n of [2, 4, 6, 1]) {
        for (const product of ['Lab "A"', "USB \\ B", "", "long".repeat(12)]) {
          const args = [n, product, "Keys", "Pads", "Lights", "Bass", "Drums", "Feed"];
          const host = spawnSync("build/profile", ["--midi", ports, ...args.slice(0, ports + 2)], {
            encoding: "utf8",
          });
          const expected = JSON.parse(host.stdout);
          assert.deepEqual(JSON.parse(model(n, ports, ...args.slice(1))), expected);
          assert.equal(!!expected.header, host.status === 0);
        }
      }
    console.log("96 native and WebAssembly profiles matched");
  })
  .catch((e) => {
    console.error(e);
    process.exit(1);
  });
