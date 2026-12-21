import { zipSync, strToU8 } from "fflate";
import { audio, output, onSilence, soundEnabled, pcmPreview } from "./sound.js";
import { readBank } from "../r98/read.js";
import { phrase, hits, stepFrames } from "../r98/phrase.js";
import vectors from "../r98/vectors.json" with { type: "json" };
import sdURL from "../r98/stage/BANK.BIN?url&inline";
import flashURL from "../r98/flash/BANK.BIN?url&inline";
import license from "../LICENSE?raw";
import "./concert.css";

const panel = document.getElementById("r98");
const get = (id) => document.getElementById("bank" + id);
const status = get("Status");
const pads = [];
let source = "sd",
  velocity = 96,
  banks;
const info = () => vectors[source];
const samples = () => banks[source].samples;
const number = (n) => n.toLocaleString("en-US");

function read(uri) {
  const bytes = Uint8Array.from(atob(uri.split(",")[1]), (c) =>
    c.charCodeAt(0),
  );
  return { bytes, samples: readBank(bytes) };
}

// Show the actual attack shape, using the same time and amplitude scales for
// SD and flash. One vertical line per 2 ms of signed mono source data.
function waveform(pcm) {
  const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
  svg.setAttribute("viewBox", "0 0 232 48");
  svg.setAttribute("aria-hidden", "true");
  svg.setAttribute("preserveAspectRatio", "none");
  const path = document.createElementNS(svg.namespaceURI, "path");
  let d = "";
  for (let i = 0; i < pcm.length; i += 48) {
    const chunk = pcm.subarray(i, i + 48);
    const top = 24 - Math.max(0, ...chunk) / 512;
    const bottom = 24 - Math.min(0, ...chunk) / 512;
    d += "M" + (i / 24 + 1) + " " + top + "V" + bottom;
  }
  path.setAttribute("d", d);
  svg.append(path);
  return svg;
}

const stopPhrase = pcmPreview(
  get("Play"),
  "the concert phrase",
  () => ({ pcm: [phrase(samples())], rate: 48000 }),
  (time) => {
    get("Progress").value = time ?? 0;
    const step = time === null ? -1 : Math.floor((time * 48000) / stepFrames);
    pads.forEach((pad, id) =>
      pad.classList.toggle(
        "beat",
        !pad.disabled &&
          hits.some(([at, voice]) => step === at && id === voice),
      ),
    );
  },
  status,
);

// A new strike chokes only a previous hit of the same pad. Cancel pending
// resumes on mute, navigation and source changes.
const voices = new Map();
function stopPads() {
  for (const hit of voices.values()) hit.node?.stop();
  voices.clear();
  pads.forEach((pad) => pad.classList.remove("struck"));
  status.textContent = "";
}
onSilence(stopPads);
async function strike(id) {
  if (!soundEnabled()) {
    status.textContent = "Enable sound in the header, then strike a pad.";
    return;
  }
  status.textContent = "";
  const hit = { node: null };
  voices.get(id)?.node?.stop();
  voices.set(id, hit);
  try {
    const ctx = audio(),
      strength = velocity;
    await ctx.resume();
    if (voices.get(id) !== hit) return;
    const voice = ctx.createBufferSource();
    const pcm = samples().get(id).pcm;
    const buffer = ctx.createBuffer(1, pcm.length, 24000);
    const channel = buffer.getChannelData(0);
    for (let i = 0; i < pcm.length; i++)
      channel[i] = Math.trunc((pcm[i] * strength) / 127) / 65536;
    voice.buffer = buffer;
    pads[id].classList.add("struck");
    voice.connect(output());
    voice.onended = () => {
      voice.disconnect();
      if (voices.get(id) === hit) {
        voices.delete(id);
        pads[id].classList.remove("struck");
      }
    };
    voice.start();
    hit.node = voice;
  } catch (e) {
    if (voices.get(id) !== hit) return;
    voices.delete(id);
    pads[id].classList.remove("struck");
    status.textContent = "Pad unavailable. " + e.message;
  }
}
function stop() {
  stopPads();
  stopPhrase();
}
function select(kind) {
  stop();
  source = kind;
  get("SD").setAttribute("aria-pressed", String(kind === "sd"));
  get("Flash").setAttribute("aria-pressed", String(kind === "flash"));
  get("Size").textContent =
    number(info().bytes) +
    " of " +
    number(info().limit) +
    " bytes · " +
    samples().size +
    " sounds · Payload CRC32 " +
    info().payloadCRC32;
  for (const { id, name } of vectors.sd.entries) {
    const sample = samples().get(id);
    const pad = pads[id];
    pad.disabled = !sample;
    const title = document.createElement("strong"),
      duration = document.createElement("small");
    title.textContent = name;
    duration.textContent = sample ? sample.pcm.length / 24 + " ms" : "SD only";
    pad.replaceChildren(title, duration, waveform(sample?.pcm ?? []));
  }
}

function init() {
  banks = { sd: read(sdURL), flash: read(flashURL) };
  get("SD").onclick = () => select("sd");
  get("Flash").onclick = () => select("flash");
  for (const v of vectors.strengths) {
    const button = document.createElement("button");
    button.textContent = v;
    button.setAttribute("aria-pressed", String(v === velocity));
    button.onclick = () => {
      velocity = v;
      for (const b of get("Velocity").querySelectorAll("button"))
        b.setAttribute("aria-pressed", String(b === button));
    };
    get("Velocity").append(button);
  }
  for (const { id } of vectors.sd.entries) {
    const pad = document.createElement("button");
    pad.onclick = () => strike(id);
    get("Pads").append(pad);
    pads.push(pad);
  }
  select("sd");
}

get("Zip").onclick = () => {
  const files = {
    "stage/BANK.BIN": banks.sd.bytes,
    "stage/LICENSE.TXT": strToU8(license),
    "flash/BANK.BIN": banks.flash.bytes,
    "flash/LICENSE.TXT": strToU8(license),
    "vectors.json": strToU8(JSON.stringify(vectors, null, 2) + "\n"),
  };
  const zip = zipSync(files, { mtime: new Date(2026, 11, 21) });
  const a = document.createElement("a");
  a.download = "NIGHT 8 banks.zip";
  a.href = URL.createObjectURL(new Blob([zip], { type: "application/zip" }));
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 10000);
};
const picker = get("Upload");
get("Check").onclick = () => picker.click();
picker.onchange = async () => {
  const file = picker.files[0];
  picker.value = "";
  if (!file) return;
  try {
    if (file.size > 65536) throw Error("size");
    const bytes = new Uint8Array(await file.arrayBuffer());
    readBank(bytes);
    const match = Object.keys(banks).find(
      (k) =>
        bytes.length === banks[k].bytes.length &&
        bytes.every((v, i) => v === banks[k].bytes[i]),
    );
    get("Result").textContent = match
      ? "Exact match for the " + (match === "sd" ? "SD" : "flash") + " bank."
      : "Valid MMB1 file with different content.";
  } catch (e) {
    get("Result").textContent =
      "Bank rejected (" + e.message + "). Your preview is unchanged.";
  }
};

export function concertView(visible) {
  panel.hidden = !visible;
  if (!visible) stop();
  else if (!banks) init();
}
