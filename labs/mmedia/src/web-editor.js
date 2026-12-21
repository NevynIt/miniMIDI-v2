// Entry point for the self-contained web copy of either R90 editor.
// The controls and their state import/export stay in the original HTML.
import { initSound, pcmPreview } from "./sound.js";
import { probe, keys } from "../r90/instrument.js";
import { originals } from "../r46/originals.js";
import { reopen } from "./indexer.js";

const get = (id) => document.getElementById(id);
initSound();
const controls = Array.from(document.querySelectorAll("input[type=range]"));
const { index, layout } = JSON.parse(get("reedData").textContent);
const name = "Keys/Reed.sf2";
const pack = reopen(
  Uint8Array.from(index),
  new Map([[name, new File([originals()[name]], "Reed.sf2")]]),
);
const stop = pcmPreview(
  get("listen"),
  "Reed",
  async () => {
    const { pcm } = await probe({
      pack: await pack,
      layout,
      snapshot: () =>
        Object.fromEntries(keys.map((key, i) => [key, +controls[i].value])),
    });
    return { pcm: [pcm, pcm], rate: 48000 };
  },
  (time) => {
    get("position").value = time ?? 0;
  },
  get("playStatus"),
);
document.addEventListener("input", stop);
document.addEventListener("change", stop);
document.getElementById("presets")?.addEventListener("click", stop);
