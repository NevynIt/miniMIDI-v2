import wasm from "./reader.js";

const errors = [
  "ok",
  "size",
  "magic",
  "version",
  "count",
  "crc",
  "id",
  "root",
  "reserved",
  "offset",
  "frames",
  "overlap",
];
let module;

// The same C++ decoder as Alpha. Use byte reads to retain signed PCM16LE
// semantics even on a big-endian machine.
export function readBank(bytes) {
  if (bytes.length > 65536) throw Error("size");
  module ??= new WebAssembly.Module(
    Uint8Array.from(atob(wasm), (c) => c.charCodeAt(0)),
  );
  const api = new WebAssembly.Instance(module).exports;
  const buffer = api.memory.buffer;
  new Uint8Array(buffer, api.buffer(), bytes.length).set(bytes);
  const error = api.load(bytes.length);
  if (error) throw Error(errors[error]);
  const samples = new Map();
  for (let id = 0; id < 10; id++) {
    const n = api.frames(id);
    if (!n) continue;
    const pos = api.pcm(id);
    const data = new DataView(buffer, pos, 2 * n);
    const pcm = Int16Array.from({ length: n }, (_, i) =>
      data.getInt16(2 * i, true),
    );
    samples.set(id, {
      id,
      root: api.root(id),
      offset: pos - api.buffer(),
      pcm,
    });
  }
  return samples;
}
