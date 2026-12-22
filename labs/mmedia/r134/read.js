// The same bounded Reader, Stage, R12 player and transfer clock as the
// native tests. Only the original comparison fixtures enter the test volume.
import encoded from "./reader.js";
import { instruments, examples } from "./originals.js";
export function openExamples() {
  const module = new WebAssembly.Module(
    Uint8Array.from(atob(encoded), (c) => c.charCodeAt(0)),
  );
  const vm = new WebAssembly.Instance(module).exports;
  vm._initialize();
  const ram = vm.memory.buffer;
  const name = (p) =>
    new Uint8Array(ram, vm.filename(), 64).set(
      new TextEncoder().encode(p + "\0"),
    );
  for (const [path, bytes] of Object.entries(instruments())) {
    name(path);
    const dst = vm.addfile(bytes.length);
    if (!dst) throw Error("Source storage full");
    new Uint8Array(ram, dst, bytes.length).set(bytes);
  }
  return (sf, preset, key, delay) => {
    const path = sf ? "Light.sf2" : examples[preset].title + ".dspreset";
    name(path);
    const pos = vm.run(sf ? preset : 0, key, delay);
    if (!pos) throw Error("Unable to read example");
    const [
      zones,
      bank,
      program,
      preload,
      loadMs,
      resident,
      reads,
      bytes,
      starved,
      missing,
      attacks,
      peak,
      metadata,
      index,
    ] = new Uint32Array(ram, pos, 14);
    const ms = preset < 2 ? 1800 : 4000;
    const pcm = [vm.left(), vm.right()].map(
      (at) => new Int16Array(ram, at, ms * 48),
    );
    return {
      path,
      zones,
      bank,
      program,
      preload,
      loadMs,
      resident,
      reads,
      bytes,
      starved,
      missing,
      attacks,
      peak,
      metadata,
      index,
      pcm,
      rate: 48000,
      ms,
      marks: new Uint8Array(ram, vm.timeline(), ms),
    };
  };
}
