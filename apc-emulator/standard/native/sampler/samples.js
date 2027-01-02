// Adapted from the mMedia test fixture. Make ordinary files in memory so the
// demo exercises the same folder scanner and playback engines as a real card.
function join(...parts) {
  const arrays = parts.map((p) =>
    typeof p === "string" ? new TextEncoder().encode(p) : p,
  );
  const out = new Uint8Array(arrays.reduce((n, a) => n + a.length, 0));
  let offset = 0;
  for (const a of arrays) {
    out.set(a, offset);
    offset += a.length;
  }
  return out;
}
const u = (n) => [n & 255, (n >> 8) & 255],
  l = (n) => [...u(n), ...u(n >> 16)];
const chunk = (id, ...parts) => {
  const b = join(...parts);
  return join(id, l(b.length), b, b.length % 2 ? [0] : []);
};
const list = (id, ...parts) => chunk("LIST", id, ...parts);
const name = (s) => {
  const b = new Uint8Array(20);
  b.set(new TextEncoder().encode(s).subarray(0, 19));
  return b;
};

// Mono PCM16 at 22,050 Hz. Each SoundFont contains one unlooped C4 sample.
export function wave(pcm, rate = 22050) {
  return chunk(
    "RIFF",
    "WAVE",
    chunk("fmt ", u(1), u(1), l(rate), l(rate * 2), u(2), u(16)),
    chunk("data", pcm),
  );
}
export function soundfont(pcm, patchName) {
  const frames = pcm.length / 2;
  return chunk(
    "RIFF",
    "sfbk",
    list(
      "INFO",
      chunk("ifil", u(2), u(1)),
      chunk("isng", "EMU8000\0"),
      chunk("INAM", "mMedia\0\0"),
    ),
    list("sdta", chunk("smpl", pcm, new Uint8Array(46 * 2))),
    list(
      "pdta",
      chunk(
        "phdr",
        name(patchName),
        u(0),
        u(0),
        u(0),
        new Uint8Array(12),
        name("EOP"),
        u(0),
        u(0),
        u(1),
        new Uint8Array(12),
      ),
      chunk("pbag", u(0), u(0), u(1), u(0)),
      chunk("pmod", new Uint8Array(10)),
      chunk("pgen", u(41), u(0), l(0)),
      chunk("inst", name("Tone"), u(0), name("EOI"), u(1)),
      chunk("ibag", u(0), u(0), u(1), u(0)),
      chunk("imod", new Uint8Array(10)),
      chunk("igen", u(53), u(0), l(0)),
      chunk(
        "shdr",
        name("C4"),
        l(0),
        l(frames),
        l(8),
        l(frames - 8),
        l(22050),
        [60, 0],
        u(0),
        u(1),
        name("EOS"),
        new Uint8Array(26),
      ),
    ),
  );
}

// Shared RIFF writers for the R134 original comparison instruments.
export function riffWriters() {
  return { join, u, l, chunk, list, name };
}
