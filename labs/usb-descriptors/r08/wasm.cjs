// No browser audio graph or device APIs. Render only to the WASM buffer.
global.self = { location: { href: "file:///pico.js" } };
global.importScripts = () => {};
global.postMessage = (m) => { if (m.log) process.stderr.write(m.log); };
const pico = require("../build/studio-sim/pico.js")({});
pico._storage();
if (!pico._start()) throw Error("boot");
require("readline").createInterface({ input: process.stdin }).on("line", (line) => {
  if (line.startsWith("run ")) {
    let hash = 2166136261, count = [0, 0];
    for (let b = Number(line.slice(4)); b > 0; --b) {
      const pos = pico._render() / 2;
      for (let i = 0; i < 128; i++) {
        const sample = pico.HEAP16[pos + i];
        if (sample) count[i & 1]++;
        hash = Math.imul(hash ^ (sample & 65535), 16777619);
      }
    }
    console.log(JSON.stringify([hash >>> 0, ...count]));
  } else if (line === "detach") {
    pico._detach();
    console.log("OK");
  } else if (line === "trace" || line === "endtrace") console.log("OK");
  else {
    const raw = line.startsWith("!");
    console.log(pico.ccall("command", "string", ["string", "number"], [line.slice(+raw), +raw]));
  }
});
