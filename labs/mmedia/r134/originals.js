// MIT. Original signals with matched SF2 and loose Decent Sampler mappings.
// Deterministically generated in memory. Frequencies are periodic for the
// held voices so their first loop can stay in the attack cache.
import { riffWriters, wave } from "../src/samples.js";
const { join, u, l, chunk, list, name } = riffWriters();

const text = (s) => new TextEncoder().encode(s);
const sin = (x) => Math.sin(2 * Math.PI * x);
const samples = [
  [
    "Wood",
    1600,
    (i, t) =>
      0.72 * sin(550 * t + 1.8 * (1 - Math.exp(-310 * t))) * Math.exp(-66 * t),
  ],
  [
    "Wire",
    1800,
    (i, t) => (0.53 * sin(1230 * t) + 0.32 * sin(3405 * t)) * Math.exp(-40 * t),
  ],
  [
    "Felt",
    1700,
    (i, t) => 0.67 * sin(170 * t + 0.34 * sin(72 * t)) * Math.exp(-55 * t),
  ],
  [
    "Dusk",
    77175,
    (i, t) =>
      0.62 *
      (sin(261.626 * t) + 0.19 * sin(523.252 * t) + 0.17 * sin(779 * t)) *
      Math.exp(-0.94 * t),
  ],
  [
    "North",
    55125,
    (i) => 0.46 * sin(i / 100) + 0.11 * sin(i / 50) + 0.04 * sin((3 * i) / 100),
  ],
  [
    "South",
    55125,
    (i) => 0.4 * sin(i / 100) + 0.16 * sin((3 * i) / 100) + 0.08 * sin(i / 25),
  ],
];
function signal([, n, fn]) {
  const b = new Uint8Array(2 * n),
    d = new DataView(b.buffer);
  for (let i = 0; i < n; ++i) {
    const value = fn(i, i / 22050) * Math.min(i / 48, 1, (n - i - 1) / 180);
    d.setInt16(2 * i, Math.round(16500 * value), true);
  }
  return b;
}
export const examples = [
  { title: "Wood", kind: "Short · single", zones: [[0, 48, 72, 1, 127, 60]] },
  {
    title: "Switch",
    kind: "Short · layered",
    zones: [
      [2, 48, 59, 1, 127, 55],
      [0, 60, 72, 1, 127, 60],
      [1, 60, 72, 80, 127, 60],
    ],
  },
  { title: "Dusk", kind: "Long · single", zones: [[3, 48, 84, 1, 127, 60]] },
  {
    title: "Lantern",
    kind: "Long · layered",
    zones: [
      [4, 45, 72, 1, 127, 57, -60],
      [5, 45, 72, 72, 127, 57, 60],
    ],
  },
];
function loose({ zones }, index) {
  const body = zones
    .map(
      ([i, lo, hi, low, high, root, pan = 0]) =>
        '    <sample path="Waves/' +
        samples[i][0] +
        '.wav" rootNote="' +
        root +
        '" loNote="' +
        lo +
        '" hiNote="' +
        hi +
        '" loVel="' +
        low +
        '" hiVel="' +
        high +
        '" pan="' +
        pan +
        '"/>',
    )
    .join("\n");
  const extra =
    index === 3
      ? ' loopEnabled="true" loopStart="300" loopEnd="1899" ampEnvAttack="0.012" ampEnvRelease="0.23"'
      : "";
  return text(
    '<DecentSampler>\n  <groups volume="-2dB" release="0.085">\n   <group' +
      extra +
      ">\n" +
      body +
      "\n   </group>\n  </groups>\n</DecentSampler>\n",
  );
}
function bank(pcm, count) {
  const ph = [],
    pb = [],
    pg = [],
    inst = [],
    ib = [],
    ig = [],
    sh = [];
  const gen = (op, x) => join(u(op), u(x));
  const phdr = (title, program, bank, bag) =>
    join(name(title), u(program), u(bank), u(bag), new Uint8Array(12));
  for (let i = 0; i < count; i++) {
    const n = i % 4;
    ph.push(
      phdr(examples[n].title, i % 128, 7 + Math.floor(i / 128), pb.length),
    );
    pb.push(gen(pg.length, 0));
    pg.push(gen(48, 20)); // global preset attenuation
    pb.push(gen(pg.length, 0));
    pg.push(gen(43, 0x7f00), gen(41, n));
  }
  ph.push(phdr("EOP", 0, 0, pb.length));
  pb.push(gen(pg.length, 0));
  pg.push(l(0));
  for (const [k, { title, zones }] of examples.entries()) {
    inst.push(join(name(title), u(ib.length)));
    ib.push(gen(ig.length, 0));
    ig.push(
      gen(34, k === 3 ? -7657 : -12000),
      gen(38, k === 3 ? -2544 : -4268),
    );
    for (const [i, lo, hi, low, high, root, pan = 0] of zones) {
      ib.push(gen(ig.length, 0));
      ig.push(
        gen(43, lo + (hi << 8)),
        gen(44, low + (high << 8)),
        gen(17, pan * 5),
        gen(58, root),
      );
      if (k === 3) ig.push(gen(54, 1));
      ig.push(gen(53, i));
    }
  }
  inst.push(join(name("EOI"), u(ib.length)));
  ib.push(gen(ig.length, 0));
  ig.push(l(0));
  let start = 0;
  for (const [i, [title, n]] of samples.entries()) {
    const stereo = i >= 4;
    sh.push(
      join(
        name(title),
        l(start),
        l(start + n),
        l(start + (stereo ? 300 : 8)),
        l(start + (stereo ? 1900 : n - 8)),
        l(22050),
        [stereo ? 57 : 60, 0],
        u(stereo ? 9 - i : 0),
        u(i === 4 ? 4 : i === 5 ? 2 : 1),
      ),
    );
    start += n + 46;
  }
  sh.push(join(name("EOS"), new Uint8Array(26)));
  return chunk(
    "RIFF",
    "sfbk",
    list(
      "INFO",
      chunk("ifil", u(2), u(1)),
      chunk("isng", "EMU8000\0"),
      chunk("INAM", "mMedia R134\0"),
    ),
    list("sdta", chunk("smpl", ...pcm.flatMap((b) => [b, new Uint8Array(92)]))),
    list(
      "pdta",
      chunk("phdr", ...ph),
      chunk("pbag", ...pb),
      chunk("pmod", new Uint8Array(10)),
      chunk("pgen", ...pg),
      chunk("inst", ...inst),
      chunk("ibag", ...ib),
      chunk("imod", new Uint8Array(10)),
      chunk("igen", ...ig),
      chunk("shdr", ...sh),
    ),
  );
}
export function instruments(count = 4) {
  const pcm = samples.map(signal);
  const files = { "Light.sf2": bank(pcm, count) };
  for (const [i, e] of examples.entries())
    files[e.title + ".dspreset"] = loose(e, i);
  for (const [i, [title]] of samples.entries())
    files["Waves/" + title + ".wav"] = wave(pcm[i]);
  return files;
}

export function labExample(license) {
  const files = instruments();
  delete files["Light.sf2"];
  files["LICENSE.txt"] = license;
  files["README.txt"] = text(
    "miniMIDI mMedia R134 lab example. Original generated instruments under MIT.\nWood and Switch are short. Play Switch across B3 and C4, above and below velocity 80.\nDusk is a 3.5 second tail at middle C. Hold Lantern at A3 with a pedal and vary velocity around 72.\n",
  );
  return files;
}
