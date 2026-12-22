// A small, self-contained loose preset for the R139 player. Lab signals only.
import { mkdirSync, writeFileSync, readFileSync } from "node:fs";
import { instruments } from "../r134/originals.js";
import { convert } from "./filter.js";
const folder = process.argv[2];
if (!folder) throw Error("Supply a new output directory");
mkdirSync(folder);
mkdirSync(folder + "/Waves");
const inputs = instruments();
const source = {
  path: "Waves/Dusk.wav",
  offset: 44,
  frames: 77175,
  rate: 22050,
  bits: 16,
  channels: 1,
  loop: 0,
};
const read = (p, at, n) => inputs[p].subarray(at, at + n);
let bytes = 0;
function save(name, data) {
  writeFileSync(folder + "/" + name, data, { flag: "wx" });
  bytes += data.length;
}
let body = "";
for (const [oct, lo, hi] of [
  [0, 48, 60],
  [1, 61, 72],
  [2, 73, 84],
]) {
  const dst = { ...source, frames: Math.round(source.frames / 2 ** oct) };
  const { out, clipped } = convert(read, source, dst, 2 ** oct);
  if (clipped) throw Error("Clipped signal");
  const path = "Waves/Dusk" + oct + ".wav";
  save(path, out);
  body +=
    '<sample path="' +
    path +
    '" rootNote="' +
    (60 + 12 * oct) +
    '" loNote="' +
    lo +
    '" hiNote="' +
    hi +
    '" loVel="1"/>\n';
}
save(
  "Dusk.dspreset",
  new TextEncoder().encode(
    '<DecentSampler><groups volume="-2dB" release="0.085"><group>\n' +
      body +
      "</group></groups></DecentSampler>\n",
  ),
);
console.log("Dusk.dspreset + 3 WAVs", bytes, "bytes");
save("LICENSE.txt", readFileSync(new URL("../LICENSE", import.meta.url)));
