// Build isolated, file-backed fixtures. Use R12's actual DOM parser and
// released WASM player as independent oracles. No audio device is opened.
import assert from "node:assert/strict";
import { readFileSync, mkdirSync, writeFileSync } from "node:fs";
import { dirname, join as pathJoin } from "node:path";
import { crc32 } from "node:zlib";
import { chromium } from "@playwright/test";
import { engine, fill } from "../src/sampler.js";
import { reopen } from "../src/indexer.js";
import { riffWriters } from "../src/samples.js";
import { originals } from "../r46/originals.js";
import { instruments, examples } from "./originals.js";
import { writePack, readPack } from "../r46/pack.mjs";
import { verify } from "../r46/project.js";

const { chunk, u, l } = riffWriters();
const dir = process.argv[2];
if (!dir) throw Error("Use node r134/reference.mjs NEW_LOCAL_DIRECTORY");
mkdirSync(dir);
function put(path, bytes) {
  const to = pathJoin(dir, path);
  mkdirSync(dirname(to), { recursive: true });
  writeFileSync(to, bytes, { flag: "wx" });
}
const prior = pathJoin(dir, "Finished");
await writePack(prior);
await verify(readPack(prior));

const matrix = instruments();
const extra = "Grand hall/" + "Été ".repeat(36) + "二/Part";
const xml = Buffer.from(
  '<?xml version="1.0"?><DecentSampler><ui><![CDATA[<img>]]></ui><!--' +
    "a".repeat(2021) +
    "-->" +
    '<groups volume="-3dB" globalTuning="0.05" ampEnvAttack="0.003" decay="1e-2" sustain=".85"><group volume="0.6" groupTuning="-0.1" rootNote="60" loNote="57" hiNote="72" seqMode="round_robin" release="0.09">' +
    '<sample path="../Leaf &amp; Sea.wav" seqPosition="1" tuning=".25" start="20" end="2600" loopDuringRelease="false"/>' +
    '<sample path="..\\Leaf &amp; Sea.wav" seqPosition="2" tuning="-0.25" pan="-30"/>' +
    '</group><group trigger="release"><sample path="../Leaf &#x26; Sea.wav" rootNote="60" loNote="57" hiNote="72" volume="-9dB" loopEnabled="false"/></group></groups></DecentSampler>',
);
function stereo() {
  const pcm = Buffer.alloc(3000 * 6);
  for (let i = 0; i < 3000; i++)
    for (let c = 0; c < 2; c++)
      pcm.writeIntLE(
        Math.round(1800000 * Math.sin((i * Math.PI * 2) / (96 + c * 4))),
        i * 6 + 3 * c,
        3,
      );
  return chunk(
    "RIFF",
    "WAVE",
    chunk("JUNK", [1]),
    chunk(
      "fmt ",
      u(65534),
      u(2),
      l(24000),
      l(144000),
      u(6),
      u(24),
      u(22),
      u(24),
      l(3),
      [1, 0, 0, 0, 0, 0, 16, 0, 128, 0, 0, 170, 0, 56, 155, 113],
    ),
    chunk(
      "smpl",
      new Uint8Array(28),
      l(1),
      new Uint8Array(12),
      l(220),
      l(1259),
      new Uint8Array(8),
    ),
    chunk("data", pcm),
  );
}
// A bank larger than either on-target region table. Its three hot SF2
// tables are many pages apart. Compare a bounded eight-key window.
function layered() {
  const { name, list, join } = riffWriters();
  const rec = (a, b) => join(u(a), u(b));
  const ibag = [],
    igen = [];
  for (let key = 0; key < 128; key++) {
    for (let velocity = 0; velocity < 128; velocity += 32) {
      ibag.push(rec(igen.length, 0));
      igen.push(
        rec(43, key * 257),
        rec(44, velocity + 256 * (velocity + 31)),
        rec(48, 96 - velocity),
        rec(53, 0),
      );
    }
  }
  ibag.push(rec(igen.length, 0));
  igen.push(l(0));
  const pcm = matrix["Waves/Wood.wav"].subarray(44);
  const length = pcm.length / 2;
  return chunk(
    "RIFF",
    "sfbk",
    list(
      "INFO",
      chunk("ifil", u(2), u(1)),
      chunk("isng", "EMU8000\0"),
      chunk("INAM", "Window\0\0"),
    ),
    list("sdta", chunk("smpl", pcm, new Uint8Array(92))),
    list(
      "pdta",
      chunk(
        "phdr",
        name("Window"),
        new Uint8Array(18),
        name("EOP"),
        l(0),
        u(1),
        new Uint8Array(12),
      ),
      chunk("pbag", l(0), rec(1, 0)),
      chunk("pmod", new Uint8Array(10)),
      chunk("pgen", rec(41, 0), l(0)),
      chunk("inst", name("Keys"), u(0), name("EOI"), u(512)),
      chunk("ibag", ...ibag),
      chunk("imod", new Uint8Array(10)),
      chunk("igen", ...igen),
      chunk(
        "shdr",
        name("Wood"),
        l(0),
        l(length),
        l(8),
        l(length - 8),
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
const files = {
  ...matrix,
  ...originals(),
  "Window.sf2": layered(),
  "Many.sf2": instruments(384)["Light.sf2"],
  [extra + "/Night.dspreset"]: xml,
  [dirname(extra) + "/Leaf & Sea.wav"]: stereo(),
};
for (const [path, b] of Object.entries(files)) put(path, b);

const cases = [
  ...examples.map((e, i) => ["Light.sf2", i, i]),
  ...examples.map((e, i) => [e.title + ".dspreset", 0, i]),
  ["Keys/Reed.sf2", 0, 2],
  ["Bells/Halo.dspreset", 0, 4],
  ["Kit/Pocket.dspreset", 0, 5],
  [extra + "/Night.dspreset", 0, 6],
  ["Many.sf2", 383, 3],
  ["Window.sf2", 0, 0],
];
const on = (b, k, v) => [b, 144, k, v],
  off = (b, k) => [b, 128, k, 0],
  pedal = (b, v) => [b, 176, 64, v];
const songs = [
  [
    on(0, 60, 90),
    off(10, 60),
    on(14, 60, 88),
    off(23, 60),
    on(29, 67, 118),
    off(80, 67),
  ],
  [
    on(0, 59, 114),
    off(27, 59),
    on(41, 60, 79),
    off(62, 60),
    on(80, 60, 80),
    off(99, 60),
    on(120, 72, 97),
    off(161, 72),
  ],
  [on(0, 60, 105), off(2800, 60)],
  [
    on(0, 57, 71),
    on(22, 60, 72),
    on(48, 64, 100),
    pedal(53, 127),
    off(70, 57),
    off(80, 60),
    off(99, 64),
    on(108, 69, 105),
    off(150, 69),
    pedal(1200, 0),
  ],
  [on(0, 72, 118), off(520, 72)],
  [36, 38, 42, 46, 39, 41, 45, 49].flatMap((key, i) => [
    on(i * 100, key, 90),
    off(i * 100 + 80, key),
  ]),
  [
    on(0, 60, 95),
    pedal(16, 127),
    off(60, 60),
    pedal(150, 0),
    on(200, 60, 103),
    off(317, 60),
    on(400, 60, 79),
    off(557, 60),
  ],
];
const browser = await chromium.launch({
  args: [
    "--mute-audio",
    "--disable-audio-input",
    "--disable-audio-output",
    "--no-proxy-server",
  ],
});
try {
  const page = await browser.newPage({ offline: true });
  await page.addScriptTag({
    content: readFileSync(
      new URL("../src/indexer.js", import.meta.url),
      "utf8",
    ).replaceAll("export ", ""),
  });
  const references = await page.evaluate(
    async ({ pairs, cases }) => {
      const f = new Map(
        pairs.map(([name, data]) => [
          name,
          new File([Uint8Array.from(atob(data), (c) => c.charCodeAt(0))], name),
        ]),
      );
      const a = [];
      for (const [path, ordinal] of cases) {
        const pack = await prepare(f, path, ordinal);
        const { bytes } = path === "Window.sf2" ? keyRange(pack, 60, 67) : pack;
        a.push([...bytes]);
      }
      return a;
    },
    {
      pairs: Object.entries(files).map(([name, data]) => [
        name,
        Buffer.from(data).toString("base64"),
      ]),
      cases,
    },
  );
  const map = new Map(
    Object.entries(files).map(([name, b]) => [name, new File([b], name)]),
  );
  const result = [];
  for (const [i, [path, ordinal, tune]] of cases.entries()) {
    const bytes = Uint8Array.from(references[i]),
      pack = await reopen(bytes, map);
    const vm = await engine();
    new Uint8Array(vm.memory.buffer, vm.image(), bytes.length).set(bytes);
    assert(vm.load(bytes.length, 0, 12, 1));
    const events = songs[tune];
    const blocks = Math.max(512, events.at(-1)[0] + 512);
    let digest = 0,
      pos = 0;
    for (let b = 0; b < blocks; b++) {
      while (events[pos]?.[0] === b) vm.send(...events[pos++].slice(1));
      await fill(vm, pack);
      const left = vm.render(0);
      for (const p of [left, vm.right()])
        digest = crc32(new Uint8Array(vm.memory.buffer, p, 128), digest);
    }
    const stats = new Uint32Array(vm.memory.buffer, vm.counts(), 9);
    assert(stats[1] > 0 && !stats[4] && !stats[5] && !stats[6] && !vm.active());
    put("ref/" + i + ".mmi", bytes);
    result.push(
      [
        path,
        [
          ordinal,
          blocks,
          digest,
          stats[1],
          stats[2],
          stats[7],
          events.length,
          ...events.flat(),
        ].join(" "),
      ].join("\n"),
    );
  }
  put("cases", result.join("\n") + "\n");
  console.log(
    "R46 verified, R12 DOM indexes and dry WASM stereo reference renders",
    cases.length,
  );
} finally {
  await browser.close();
}
