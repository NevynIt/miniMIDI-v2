// R12 · build a compact catalogue over original files. No device or network access.
// Format notes: SoundFont 2.04 §7–8 and the Decent Sampler groups documentation.
const crcTable = Uint32Array.from({ length: 256 }, (_, x) => {
  for (let i = 0; i < 8; i++) x = x & 1 ? (x >>> 1) ^ 0xedb88320 : x >>> 1;
  return x;
});
function update(seed, bytes) {
  for (let i = 0; i < bytes.length; i++)
    seed = crcTable[(seed ^ bytes[i]) & 255] ^ (seed >>> 8);
  return seed;
}
function requireOK(ok, msg) {
  if (!ok) throw Error(msg);
}
export async function read(file, pos, n) {
  requireOK(
    Number.isSafeInteger(pos) &&
      pos >= 0 &&
      n >= 0 &&
      pos + n <= file.size &&
      n <= 0x1000000,
    "Source range outside file or metadata too large",
  );
  const bytes = new Uint8Array(await file.slice(pos, pos + n).arrayBuffer());
  requireOK(bytes.length === n, "Short read · reopen the library");
  return bytes;
}
export async function fingerprint(file) {
  let sum = -1;
  for (let p = 0; p < file.size; p += 65536)
    sum = update(sum, await read(file, p, Math.min(65536, file.size - p)));
  return ~sum >>> 0;
}
const le = (bytes) =>
  new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
const text = (bytes) =>
  new TextDecoder().decode(bytes).replace(/\0.*$/s, "").trim();
const clamp = (v, l, h) => Math.max(l, Math.min(h, v));
function validPath(path) {
  return (
    path.length &&
    path.length <= 768 &&
    !/[:\\\x00-\x1f]/.test(path) &&
    path
      .split("/")
      .every((p) => p && p !== "." && p !== ".." && !/[. ]$/.test(p))
  );
}
function relative(base, ref) {
  const parts = base.split("/").slice(0, -1);
  requireOK(
    ref && !/^[\\/]|[:\x00-\x1f]/.test(ref),
    "Path outside the library",
  );
  for (const p of ref.split(/[\\/]/)) {
    if (p === "..") {
      requireOK(parts.length, "Path outside the library");
      parts.pop();
    } else if (p && p !== ".") parts.push(p);
  }
  const path = parts.join("/");
  requireOK(validPath(path), "Invalid asset path");
  return path;
}
async function riff(file, type) {
  const head = await read(file, 0, 12);
  const end = le(head).getUint32(4, true) + 8;
  requireOK(
    text(head.slice(0, 4)) === "RIFF" &&
      text(head.slice(8)) === type &&
      end <= file.size,
    "Invalid or truncated RIFF",
  );
  const chunks = new Map();
  let budget = 5000;
  async function walk(begin, limit, group = "") {
    for (let i = begin; i < limit;) {
      requireOK(i + 8 <= limit && --budget > 0, "Invalid chunk table");
      const h = await read(file, i, 8);
      const id = text(h.subarray(0, 4)),
        n = le(h).getUint32(4, true),
        at = i + 8;
      requireOK(at + n <= limit, "Chunk exceeds its container");
      if (type === "sfbk" && id === "LIST" && !group && n >= 4) {
        const tag = text(await read(file, at, 4));
        if (tag === "sdta" || tag === "pdta") await walk(at + 4, at + n, tag);
      } else if (!chunks.has(id)) chunks.set(id, { at, n, group });
      i = at + n + (n % 2);
    }
  }
  await walk(12, end);
  return chunks;
}
async function wav(file) {
  const chunks = await riff(file, "WAVE"),
    fmt = chunks.get("fmt"),
    data = chunks.get("data");
  requireOK(fmt && fmt.n >= 16 && data, "Missing WAV format or audio");
  const d = le(await read(file, fmt.at, Math.min(40, fmt.n)));
  const kind = d.getUint16(0, true),
    channels = d.getUint16(2, true),
    rate = d.getUint32(4, true),
    bits = d.getUint16(14, true);
  const size = (channels * bits) / 8;
  const ext =
    kind === 65534 &&
    fmt.n >= 40 &&
    d.getUint16(18, true) === bits &&
    [1, 0, 0, 0, 0, 0, 16, 0, 128, 0, 0, 170, 0, 56, 155, 113].every(
      (v, i) => d.getUint8(24 + i) === v,
    );
  requireOK(
    (kind === 1 || ext) &&
      [1, 2].includes(channels) &&
      [16, 24].includes(bits) &&
      size === d.getUint16(12, true) &&
      data.n % size === 0,
    "Requires mono or stereo PCM16/24 WAV",
  );
  let loop;
  const smpl = chunks.get("smpl");
  if (smpl && smpl.n >= 60) {
    const h = le(await read(file, smpl.at, 60));
    if (h.getUint32(28, true) && h.getUint32(40, true) === 0)
      loop = [h.getUint32(44, true), h.getUint32(48, true) + 1];
  }
  return {
    offset: data.at,
    frames: data.n / size,
    channels,
    bits,
    rate,
    size,
    loop,
  };
}
const db = (v) => Math.pow(10, v / 20);
async function decent(path, file, files, add, warn) {
  const xml = text(await read(file, 0, file.size));
  requireOK(
    !/<!DOCTYPE|<!ENTITY/i.test(xml),
    "External definitions unsupported",
  );
  const doc = new DOMParser().parseFromString(xml, "application/xml");
  requireOK(
    !doc.querySelector("parsererror") &&
      doc.documentElement.tagName === "DecentSampler",
    "Invalid Decent Sampler XML",
  );
  for (const tag of [
    "ui",
    "effects",
    "modulators",
    "midi",
    "script",
    "tags",
    "buses",
    "groups > effects",
  ])
    if (doc.querySelector(tag)) warn.add("Ignored " + tag);
  const paths = new Map();
  for (const p of files.keys()) {
    const key = p.toLowerCase();
    paths.set(key, paths.has(key) ? null : p);
  }
  const headers = new Map(),
    zones = [];
  for (const node of doc.querySelectorAll("groups > group > sample")) {
    const group = node.parentElement,
      parent = group.parentElement;
    const attr = (k, def) =>
      node.getAttribute(k) ??
      group.getAttribute(k) ??
      parent.getAttribute(k) ??
      def;
    const num = (k, def) => Number(attr(k, def));
    const rel = relative(path, node.getAttribute("path"));
    const resolved = files.has(rel) ? rel : paths.get(rel.toLowerCase());
    if (!resolved || !resolved.toLowerCase().endsWith(".wav")) {
      warn.add("Missing, ambiguous or non-WAV sample · " + rel);
      continue;
    }
    if (!headers.has(resolved)) {
      try {
        headers.set(resolved, await wav(files.get(resolved)));
      } catch (e) {
        warn.add(e.message + " · " + rel);
        headers.set(resolved, null);
      }
    }
    const w = headers.get(resolved);
    if (!w) continue;
    const start = num("start", 0),
      end = num("end", w.frames - 1) + 1;
    requireOK(
      start >= 0 && end <= w.frames && start < end,
      "Invalid sample window",
    );
    const mode = attr("seqMode", "always"),
      trigger = attr("trigger", "attack");
    if (
      !["always", "round_robin", "random"].includes(mode) ||
      !["attack", "release"].includes(trigger)
    ) {
      warn.add("Unsupported trigger or sequencing mode");
      continue;
    }
    const looping = attr("loopEnabled", w.loop ? "true" : "false") === "true";
    if (num("loopCrossfade", 0)) warn.add("Loop crossfade omitted");
    const amp = (k, def) =>
      num("ampEnv" + k[0].toUpperCase() + k.slice(1), num(k, def));
    const root = num("rootNote", 60);
    const level = [parent, group, node].reduce((v, e) => {
      const a = e.getAttribute("volume") || "0dB";
      return v * (/db$/i.test(a) ? db(parseFloat(a)) : Number(a));
    }, 1);
    const rr = mode !== "always";
    zones.push({
      file: add(resolved),
      offset: w.offset + start * w.size,
      frames: end - start,
      rate: w.rate,
      channels: w.channels,
      bits: w.bits,
      root,
      lo: num("loNote", root),
      hi: num("hiNote", root),
      low: num("loVel", 0),
      high: num("hiVel", 127),
      gain: level,
      pan: num("pan", 0) / 100,
      cents: Math.round(
        100 *
          (num("tuning", 0) + num("groupTuning", 0) + num("globalTuning", 0)),
      ),
      attack: amp("attack", 0.001),
      decay: amp("decay", 0.001),
      sustain: amp("sustain", 1),
      release: amp("release", 0.1),
      loop: looping
        ? attr("loopDuringRelease", "true") === "true"
          ? 1
          : 3
        : 0,
      begin: looping ? num("loopStart", w.loop?.[0] ?? start) - start : 0,
      end: looping
        ? num("loopEnd", w.loop ? w.loop[1] - 1 : end - 1) + 1 - start
        : 0,
      tail: (trigger === "release" ? 1 : 0) | (mode === "random" ? 2 : 0),
      position: rr ? num("seqPosition", 1) : 1,
      length: rr ? num("seqLength", 0) : 1,
    });
  }
  for (const z of zones)
    if (!z.length)
      z.length = zones.reduce(
        (v, r) =>
          r.tail === z.tail && r.lo <= z.hi && r.hi >= z.lo
            ? Math.max(v, r.position)
            : v,
        1,
      );
  return [
    { bank: 0, program: 0, title: path.split("/").pop().slice(0, -9), zones },
  ];
}
async function sf2(file, warn, which) {
  const chunks = await riff(file, "sfbk"),
    sample = chunks.get("smpl");
  requireOK(
    sample?.group === "sdta" && !(sample.n & 1),
    "Requires uncompressed SoundFont 2",
  );
  requireOK(!chunks.has("sm24"), "SF2 sm24 extensions unsupported");
  const table = {};
  for (const [id, stride] of Object.entries({
    phdr: 38,
    pbag: 4,
    pgen: 4,
    inst: 22,
    ibag: 4,
    igen: 4,
    shdr: 46,
  })) {
    const ch = chunks.get(id);
    requireOK(
      ch?.group === "pdta" && ch.n % stride === 0 && ch.n >= stride,
      "Invalid SoundFont " + id,
    );
    table[id] = le(await read(file, ch.at, ch.n));
  }
  for (const id of ["imod", "pmod"])
    if (chunks.get(id)?.n > 10) warn.add("Custom SoundFont modulation omitted");
  const { phdr, inst, shdr } = table;
  const u = (t, i) => t.getUint16(i, true);
  const range = (x) => [x & 255, (x >>> 8) & 255];
  function bags(pre, begin, end, link) {
    const b = table[pre + "bag"],
      g = table[pre + "gen"],
      out = [];
    requireOK(begin <= end && 4 * end < b.byteLength, "Invalid bag range");
    let global = {};
    for (let j = begin; j < end; j++) {
      const a = u(b, 4 * j),
        z = u(b, 4 * j + 4),
        local = {};
      requireOK(a <= z && z * 4 <= g.byteLength, "Invalid generator range");
      for (let k = a; k < z; k++) {
        const op = u(g, k * 4);
        local[op] = g.getInt16(k * 4 + 2, true);
        if (
          ![
            0, 1, 2, 3, 4, 12, 17, 34, 36, 37, 38, 41, 43, 44, 45, 48, 50, 51,
            52, 53, 54, 58,
          ].includes(op)
        )
          warn.add("Ignored generator " + op);
      }
      if (local[link] === undefined) {
        requireOK(j === begin, "Missing instrument or sample link");
        global = local;
      } else out.push({ ...global, ...local });
    }
    return out;
  }
  const list = [];
  for (let i = 0; i < phdr.byteLength - 38; i += 38) {
    if (which !== undefined && i / 38 !== which) continue;
    const zones = [];
    const preset = {
      bank: u(phdr, i + 22),
      program: u(phdr, i + 20),
      title: text(new Uint8Array(phdr.buffer, phdr.byteOffset + i, 20)),
      zones,
    };
    for (const p of bags("p", u(phdr, i + 24), u(phdr, i + 62), 41)) {
      const instrument = (p[41] & 65535) * 22;
      requireOK(instrument + 22 < inst.byteLength, "Missing SF2 instrument");
      for (const g of bags(
        "i",
        u(inst, instrument + 20),
        u(inst, instrument + 42),
        53,
      )) {
        const [ka, kb] = range(g[43] ?? 0x7f00),
          [pa, pb] = range(p[43] ?? 0x7f00);
        const [va, vb] = range(g[44] ?? 0x7f00),
          [ya, yb] = range(p[44] ?? 0x7f00);
        const lo = Math.max(ka, pa),
          hi = Math.min(kb, pb),
          low = Math.max(va, ya),
          high = Math.min(vb, yb);
        if (hi < lo || high < low) continue;
        const s = (g[53] & 65535) * 46;
        requireOK(s + 46 < shdr.byteLength, "Missing SF2 sample");
        const type = u(shdr, s + 44),
          link = u(shdr, s + 42);
        requireOK(
          [1, 2, 4, 8].includes(type),
          "Compressed or ROM SoundFont sample",
        );
        if (type !== 1)
          requireOK(link * 46 + 46 < shdr.byteLength, "Invalid stereo link");
        const point = (k, op, coarse) =>
          shdr.getUint32(s + k, true) + (g[op] || 0) + 32768 * (g[coarse] || 0);
        const start = point(20, 0, 4),
          stop = point(24, 1, 12),
          mode = (g[54] ?? 0) & 3,
          loop = mode === 2 ? 0 : mode;
        requireOK(
          start >= 0 && start < stop && stop * 2 <= sample.n,
          "Invalid SoundFont sample range",
        );
        const total = (id, initial = 0) => (g[id] ?? initial) + (p[id] ?? 0);
        const seconds = (id) =>
          total(id, -12000) <= -32768 ? 0 : 2 ** (total(id, -12000) / 1200);
        if (
          loop &&
          (point(28, 2, 45) < start ||
            point(32, 3, 50) > stop ||
            point(28, 2, 45) >= point(32, 3, 50))
        ) {
          warn.add("Invalid loop · skipped SF2 region " + s / 46);
          continue;
        }
        const pitch = shdr.getUint8(s + 40);
        zones.push({
          file: 0,
          offset: sample.at + start * 2,
          frames: stop - start,
          rate: shdr.getUint32(s + 36, true),
          bits: 16,
          channels: 1,
          root: g[58] ?? (pitch === 255 ? 60 : pitch),
          lo,
          hi,
          low,
          high,
          cents: 100 * total(51) + total(52) + shdr.getInt8(s + 41),
          pan: total(17, type === 4 ? -500 : type === 2 ? 500 : 0) / 500,
          gain: db(-total(48) / 10),
          attack: seconds(34),
          decay: seconds(36),
          sustain: db(-Math.max(0, total(37)) / 10),
          release: seconds(38),
          loop,
          begin: loop ? point(28, 2, 45) - start : 0,
          end: loop ? point(32, 3, 50) - start : 0,
          tail: 0,
          position: 1,
          length: 1,
          link: type === 1 ? 65535 : link,
        });
        requireOK(zones.length <= 65535, "Too many layered regions");
      }
    }
    if (zones.length) list.push(preset);
  }
  return list;
}
const integer = (n, max = 65535, min = 0) => {
  requireOK(
    Number.isInteger(n) && n >= min && n <= max,
    "Region value out of range",
  );
  return n;
};
// MMI1. All offsets are bytes from the start of the corresponding file.
function pack(sources, presets) {
  const enc = new TextEncoder(),
    names = [...sources.map((s) => s.path), ...presets.map((p) => p.title)].map(
      (s) => enc.encode(s + "\0"),
    );
  const zones = presets.flatMap((p) => p.zones);
  const namesAt =
    32 + 12 * (sources.length + presets.length) + 48 * zones.length;
  const out = new Uint8Array(namesAt + names.reduce((n, b) => n + b.length, 0)),
    d = le(out);
  let n = 0,
    pos = namesAt;
  function name() {
    const a = pos;
    out.set(names[n], pos);
    pos += names[n++].length;
    return a;
  }

  // Separate string cursor so all integer fields are explicitly little endian.
  let cursor = 0;
  function u16(v) {
    d.setUint16(cursor, integer(v), true);
    cursor += 2;
  }
  function u32(v) {
    d.setUint32(cursor, integer(v, 0xffffffff), true);
    cursor += 4;
  }
  u32(0x31494d4d);
  u32(out.length);
  u32(0);
  u16(sources.length);
  u16(presets.length);
  u16(zones.length);
  u16(48);
  u32(namesAt);
  u32(0);
  u32(0);
  for (const f of sources) {
    u32(f.file.size);
    u32(f.crc);
    u32(name());
  }
  let start = 0;
  for (const p of presets) {
    u16(p.bank);
    u16(p.program);
    u16(start);
    u16(p.zones.length);
    u32(name());
    start += p.zones.length;
  }
  for (const z of zones) {
    requireOK(
      z.frames > 0 &&
        z.rate >= 1 &&
        z.rate <= 192000 &&
        z.lo <= z.hi &&
        z.hi < 128 &&
        z.low <= z.high &&
        z.high < 128 &&
        z.root <= 127 &&
        z.position >= 1 &&
        z.position <= z.length,
      "Invalid note or sample mapping",
    );
    requireOK(
      !z.loop || (z.begin >= 0 && z.begin < z.end && z.end <= z.frames),
      "Invalid sample loop",
    );
    u32(z.offset);
    u32(z.frames);
    u32(z.rate);
    u32(z.begin);
    u32(z.end);
    u16(z.file);
    u16(integer(z.cents, 32767, -32768) & 65535);
    u16(Math.round(clamp(z.gain, 0, 15.999) * 4096));
    const ms = (v) => Math.round(clamp(v * 1000, 0, 65535));
    u16(ms(z.attack));
    u16(ms(z.decay));
    u16(Math.round(clamp(z.sustain, 0, 1) * 32767));
    u16(ms(z.release));
    u16(z.link ?? 65535);
    for (const v of [
      z.lo,
      z.hi,
      z.low,
      z.high,
      z.root,
      z.channels,
      z.bits,
      z.loop,
      z.tail,
      z.length,
      z.position,
      Math.round(clamp(z.pan, -1, 1) * 127) & 255,
    ])
      d.setUint8(cursor++, integer(v, 255));
  }
  requireOK(cursor === namesAt && pos === out.length, "Index packing failed");
  d.setUint32(8, ~update(-1, out.subarray(12)) >>> 0, true);
  return out;
}
export async function prepare(
  files,
  path,
  which = undefined,
  hash = fingerprint,
) {
  const warn = new Set(),
    sources = [],
    ids = new Map();
  function add(p) {
    if (!ids.has(p)) {
      requireOK(validPath(p) && files.has(p), "Invalid local path");
      ids.set(p, sources.length);
      sources.push({ path: p, file: files.get(p) });
    }
    return ids.get(p);
  }
  add(path);
  const file = files.get(path);
  let presets;
  if (/\.sf2$/i.test(path)) presets = await sf2(file, warn, which);
  else if (/\.dspreset$/i.test(path))
    presets = await decent(path, file, files, add, warn);
  else throw Error("Use a PCM16 SF2 or a loose .dspreset with WAVs");
  requireOK(
    presets.length && presets.every((p) => p.zones.length),
    "No playable regions · " + [...warn].join(", "),
  );
  for (const s of sources) s.crc = await hash(s.file);
  const bytes = pack(sources, presets);
  return { bytes, presets, sources, warnings: [...warn] };
}
export async function reopen(bytes, files) {
  const d = le(bytes),
    sources = [];
  requireOK(
    bytes.length >= 32 &&
      d.getUint32(0, true) === 0x31494d4d &&
      d.getUint32(4, true) === bytes.length &&
      d.getUint32(8, true) === ~update(-1, bytes.subarray(12)) >>> 0,
    "Invalid MMI1 index",
  );
  for (let i = 0; i < d.getUint16(12, true); i++) {
    const j = 32 + 12 * i,
      p = d.getUint32(j + 8, true),
      end = bytes.indexOf(0, p);
    requireOK(p >= d.getUint32(20, true) && end > p, "Bad file reference");
    const path = new TextDecoder("utf-8", { fatal: true }).decode(
      bytes.subarray(p, end),
    );
    requireOK(validPath(path) && files.has(path), "Missing or invalid asset");
    const file = files.get(path);
    requireOK(
      file.size === d.getUint32(j, true) &&
        (await fingerprint(file)) === d.getUint32(j + 4, true),
      "Source changed · rebuild this index",
    );
    sources.push({ file, path });
  }
  return { bytes, sources };
}

// A playable set binds each chosen preset to its position on bank 0.
export function palette(entries) {
  const sources = [],
    presets = [];
  for (const item of entries) {
    const ids = item.sources.map((source) => {
      const match = sources.findIndex((s) => s.path === source.path);
      if (match < 0) return sources.push(source) - 1;
      requireOK(
        sources[match].file.size === source.file.size &&
          sources[match].crc === source.crc,
        "A source changed between presets · prepare the set again",
      );
      return match;
    });
    for (const p of item.presets) {
      requireOK(presets.length < 128, "Use up to 128 programs");
      presets.push({
        ...p,
        bank: 0,
        program: presets.length,
        zones: p.zones.map((z) => ({ ...z, file: ids[z.file] })),
      });
    }
  }
  return { bytes: pack(sources, presets), sources, presets };
}

// Keep every velocity, alternate and release on the chosen keys. References
// into the original bank stay file-relative, including on an SD card copy.
export function keyRange(item, low, high) {
  requireOK(
    Number.isInteger(low) &&
      Number.isInteger(high) &&
      low >= 0 &&
      low <= high &&
      high <= 127,
    "Use a MIDI key range between 0 and 127",
  );
  const sources = [item.sources[0]],
    ids = new Map([[0, 0]]);
  const presets = item.presets.map((p) => {
    const zones = p.zones
      .filter((z) => z.lo <= high && z.hi >= low)
      .map((z) => {
        if (!ids.has(z.file))
          ids.set(z.file, sources.push(item.sources[z.file]) - 1);
        return {
          ...z,
          lo: Math.max(low, z.lo),
          hi: Math.min(high, z.hi),
          file: ids.get(z.file),
        };
      });
    requireOK(zones.length, "No regions on those keys");
    return { ...p, zones };
  });
  return { ...item, sources, presets, bytes: pack(sources, presets) };
}

export {wav,validPath,pack};
