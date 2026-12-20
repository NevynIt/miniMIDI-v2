// Wall time of one 32-frame job. Use a high-resolution host clock around WASM.
const fs = require('node:fs');
const module26 = new WebAssembly.Module(fs.readFileSync('build/r26/timing.wasm'));
const api = new WebAssembly.Instance(module26).exports;
api._initialize();
const ns = process.hrtime.bigint;
const durations = new Float64Array(256);
for (const burst of [0,1]) {
  api.warm(burst);
  for (let r=-8; r<48; ++r) {
    for (let order=0; order<2; ++order) {
      const enabled = (r & 1) ^ order;
      if (!api.begin_run(enabled)) throw Error('rearm');
      let ok=true, combined=0;
      for (let i=0; i<durations.length; ++i) {
        const start = ns();
        api.tick();
        durations[i] = Number(ns()-start);
        if (enabled && i===durations.length-1) {
          ok=api.analyze();
          combined=Number(ns()-start);
        }
      }
      if (!ok) throw Error('analysis failed');
      const hash=api.complete();
      if (hash<0) throw Error('incomplete');
      if (r>=0) console.log([burst, r, enabled, api.digest()>>>0, hash, combined, ...durations].join(' '));
    }
  }
}
