// Minimal RIFF test data built entirely in memory from one sine wave.
import { soundfont, wave } from "../src/samples.js";

const sine = Buffer.alloc(4000);
for (let i = 0; i < 2000; i++)
  sine.writeInt16LE(Math.round(10000 * Math.sin((i * Math.PI) / 50)), i * 2);
export const wav = wave(sine);
export const sf = soundfont(sine, "Lab sine");
export const xml =
  '<DecentSampler><groups><group><sample path="tone.wav" rootNote="60" loNote="40" hiNote="85"/></group></groups></DecentSampler>';
