import encoded from "./reader.js";
const module = new WebAssembly.Module(
  Uint8Array.from(atob(encoded), (c) => c.charCodeAt(0)),
);
const encode = new TextEncoder(),
  decode = new TextDecoder("utf-8", { fatal: true });

// The browser calls this inside a dedicated worker. Node tests use byte arrays.
// Resolve paths only against this selection. Ambiguous case folds fail closed.
export function volume(files) {
  const folded = new Map();
  for (const [path, value] of files) {
    const lower = path.toLowerCase();
    folded.set(lower, folded.has(lower) ? null : value);
  }
  const find = (path) => files.get(path) ?? folded.get(path.toLowerCase());
  const size = (path) => {
    const f = find(path);
    const n = f?.size ?? f?.byteLength;
    return n > 0 && n <= 0xffffffff ? n : 0;
  };
  let reader;
  function read(path, offset, n) {
    const f = find(path);
    if (!f || offset < 0 || n < 0 || n > 65536 || offset + n > size(path))
      throw Error("Local range is missing or too large");
    if (f instanceof Uint8Array) return f.subarray(offset, offset + n);
    reader ??= new FileReaderSync();
    const part = new Uint8Array(
      reader.readAsArrayBuffer(f.slice(offset, offset + n)),
    );
    if (part.length !== n) throw Error("Short local read");
    return part;
  }
  return { read, size };
}

export function host(disk) {
  let output, offset;
  const local = {
    write(at, n) {
      if (n > 2048 || offset + n > output.length) return 0;
      output.set(new Uint8Array(ram, at, n), offset);
      offset += n;
      return 1;
    },
    size: (at) => disk.size(text(at)),
    read: (at, off, dst, n) => {
      new Uint8Array(ram, dst, n).set(disk.read(text(at), off >>> 0, n));
      return 1;
    },
  };
  const vm = new WebAssembly.Instance(module, { local }).exports,
    ram = vm.memory.buffer;
  vm._initialize();
  function text(at) {
    const a = new Uint8Array(ram, at, 1024),
      end = a.indexOf(0);
    if (end < 0) throw Error("Unterminated reader field");
    return decode.decode(a.subarray(0, end));
  }
  function select(path) {
    const name = encode.encode(path + "\0");
    if (path.includes("\0") || name.length > 1024)
      throw Error("Invalid local path");
    new Uint8Array(ram, vm.filename(), 1024).set(name);
  }
  function check(error) {
    if (error) throw Error("R134 · " + text(error));
  }
  function describe(path, ordinal = 0) {
    select(path);
    check(vm.describe(ordinal));
    return { title: text(vm.title()), count: vm.count() };
  }
  function scan(path, ordinal = 0) {
    select(path);
    check(vm.scan(ordinal));
    const mask = vm.warnings(),
      warnings = [];
    for (let i = 1; i <= 128; i *= 2)
      if (i & mask) warnings.push(text(vm.warningText(i)));
    // R12 MMI1. Copy primitive fields before reusing this reader slot.
    const d = new DataView(ram, vm.image()),
      u = (i) => d.getUint16(i, true),
      l = (i) => d.getUint32(i, true);
    if (l(0) !== 0x31494d4d || u(18) !== 48 || u(14) !== 1)
      throw Error("Unknown sample index");
    const zones = [];
    for (let i = 0; i < u(16); i++) {
      const a = 32 + 12 * (u(12) + u(14)) + 48 * i;
      const z = {
        path: text(vm.source(u(a + 20))),
        cents: d.getInt16(a + 22, true),
        pan: d.getInt8(a + 47),
      };
      ["offset", "frames", "rate", "begin", "end"].forEach(
        (k, j) => (z[k] = l(a + 4 * j)),
      );
      ["gain", "attack", "decay", "sustain", "release", "link"].forEach(
        (k, j) => (z[k] = u(a + 24 + 2 * j)),
      );
      [
        "lo",
        "hi",
        "low",
        "high",
        "root",
        "channels",
        "bits",
        "loop",
        "trigger",
        "length",
        "position",
      ].forEach((k, j) => (z[k] = d.getUint8(a + 36 + j)));
      zones.push(z);
    }
    return {
      path,
      ordinal,
      title: text(vm.title()),
      count: vm.count(),
      mask,
      warnings,
      zones,
    };
  }
  function play(
    { path, ordinal = 0 },
    {
      key = 60,
      velocity = 99,
      mode = 0,
      notes = 1,
      trace = [34000],
      stall = 0,
      rolling = 5,
    } = {},
  ) {
    select(path);
    if (!trace.length || trace.length > 512)
      throw Error("Invalid read profile");
    new Uint32Array(ram, vm.timings(), trace.length).set(trace);
    check(
      vm.run(ordinal, key, velocity, mode, notes, trace.length, stall, rolling),
    );
    const names =
      "setup preload resident reads bytes late starved missing attacks peak clipped steals dropped first last refillUs lateBytes releases ended".split(
        " ",
      );
    const a = new Uint32Array(ram, vm.metrics(), names.length);
    return {
      ...Object.fromEntries(names.map((k, i) => [k, a[i]])),
      pcm: [vm.left(), vm.right()].map((at) =>
        new Int16Array(ram, at, 4000 * 48).slice(),
      ),
      marks: new Uint8Array(ram, vm.timeline(), 4000).slice(),
      rate: 48000,
    };
  }
  function convert({ src, step, down, dst, size }) {
    select(src.path);
    output = new Uint8Array(size);
    offset = 0;
    const clipped = vm.convert(
      src.offset,
      src.frames,
      src.rate,
      src.bits,
      src.channels,
      Math.floor(step / 12),
      down,
      dst.channels === 1,
      step % 12 !== 0,
      src.begin,
      src.end,
    );
    if (clipped < 0 || offset !== size) throw Error("Incomplete PCM16 output");
    const out = output;
    output = null;
    return { out, clipped };
  }
  function fixture(patch) {
    const out = new Uint8Array(vm.fixtureSize(patch));
    for (let i = 0; i < out.length; i += 2048) {
      const n = Math.min(2048, out.length - i);
      out.set(new Uint8Array(ram, vm.fixture(patch, i, n), n), i);
    }
    return out;
  }
  return { scan, describe, play, convert, fixture, read: disk.read };
}
