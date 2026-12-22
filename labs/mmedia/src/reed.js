import { pcmPreview } from "./sound.js";
import { zipSync } from "fflate";
import {
  makeFiles,
  openInstrument,
  probe,
  cardFile,
  pageFile,
  manifest,
} from "../r90/instrument.js";
import { volume } from "../r90/volume.js";
import reference from "../r90/manifest.json" with { type: "json" };
import costs from "../r90/results/cost.json" with { type: "json" };
import rich from "../r90/rich.html?raw";
import tiny from "../r90/tiny.html?raw";
import setup from "../r90/setup.lua?raw";
import apc from "../r90/apc.json?raw";
import presets from "../r90/presets.json?raw";
import state from "../r90/state.json?raw";
import dsp from "../../dsp-vm/studio/ember.dsp?raw";
import license from "../LICENSE?raw";
import "./reed.css";
import webPlayer from "virtual:reed-editor";
import soundStyle from "./sound.css?raw";
import webStyle from "./web-editor.css?raw";

const panel = document.getElementById("r90");
const get = (id) => document.getElementById("reed" + id);
const frame = get("Frame");
const status = get("Status");
const workspace = panel.querySelector(".reedWorkspace");
let started = false,
  rendered;
const cursor = get("Cursor");
const stopPreview = pcmPreview(
  get("Play"),
  "Reed",
  () => ({
    pcm: [rendered, rendered],
    rate: 48000,
  }),
  (time) => {
    cursor.hidden = time === null;
    if (time !== null)
      cursor.style.left = ((time * 48000) / rendered.length) * 100 + "%";
  },
  get("Playback"),
);

export function reedView(show) {
  panel.hidden = !show;
  if (!show) stopPreview();
  if (show && !started) {
    started = true;
    mount().catch((e) => {
      status.textContent = e.message;
      started = false;
    });
  }
}

function download(name, data, type) {
  const a = document.createElement("a");
  a.download = name;
  a.href = URL.createObjectURL(new Blob([data], { type }));
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 10000);
}

// Keep the verified packs intact. Only the separate browser download
// gets a transport, the real two-bar sampler and a fresh, muted header.
function webCopy(unit) {
  const doc = new DOMParser().parseFromString(unit.page || tiny, "text/html");
  const header = doc.createElement("header");
  header.id = "webHeader";
  const original = document.querySelector("a.brand");
  const home = original.cloneNode(true);
  // A file: copy must still return to the menu of the hosting lab or gallery.
  home.href = import.meta.env.MODE === "card" ? "./START.HTM" : original.href;
  home.id = "home";
  doc.querySelector("a").remove();
  const sound = document.getElementById("sound").cloneNode(true);
  sound.setAttribute("aria-pressed", "false");
  sound.querySelector("span").textContent = "Enable sound";
  header.innerHTML =
    '<div><button id="listen">Play</button><progress id="position" aria-label="Two bars of Reed" max="3.84" value="0"></progress></div><div role="status" id="playStatus"></div>';
  header.prepend(home, sound);
  doc.body.prepend(header);
  const css = doc.createElement("style");
  css.textContent = soundStyle + "\n" + webStyle;
  doc.head.append(css);
  const data = doc.createElement("script");
  data.type = "application/json";
  data.id = "reedData";
  data.textContent = JSON.stringify({
    index: Array.from(unit.pack.bytes),
    layout: unit.layout,
  });
  const script = doc.createElement("script");
  script.textContent =
    "draw(" + JSON.stringify(unit.snapshot()) + ");\n" + webPlayer;
  doc.body.append(data, script, doc.createComment(license));
  return "<!doctype html>\n" + doc.documentElement.outerHTML;
}

// The waveform and preview use the same validated two bars.
function draw(pcm) {
  const canvas = get("Scope");
  const { width: w, height: h } = canvas;
  const ctx = canvas.getContext("2d");
  ctx.clearRect(0, 0, w, h);
  ctx.fillStyle = "#10685f";
  for (let x = 0; x < w; x++) {
    let lo = 0,
      hi = 0;
    for (
      let i = Math.floor((x * pcm.length) / w);
      i < ((x + 1) * pcm.length) / w;
      i++
    ) {
      lo = Math.min(lo, pcm[i]);
      hi = Math.max(hi, pcm[i]);
    }
    ctx.fillRect(x, (0.5 - hi / 65536) * h, 1, 1 + ((hi - lo) * h) / 65536);
  }
}
async function mount() {
  const files = await makeFiles({
    setup,
    apc,
    presets,
    state,
    dsp,
    license,
    rich,
  });
  const card = await volume(files);
  const reopen = () => {
    card.mount();
    return openInstrument(card.read, reference);
  };
  let unit = await reopen(),
    saved = JSON.stringify(unit.snapshot());
  let busy = false,
    renderId = 0,
    timer;
  const labels = { heat: "Drive", tone: "Tone", level: "Level" };
  const steps = new Map();
  const post = () =>
    frame.contentWindow?.postMessage(
      { ...unit.snapshot(), presets: unit.presets },
      "*",
    );
  function refresh(message) {
    const s = unit.snapshot();
    const dirty = JSON.stringify(s) !== saved;
    for (const [key, item] of steps) item.textContent = s[key];
    get("Revision").textContent =
      "Rev " + s.revision + (dirty ? " · Edited" : " · Saved");
    get("Root").textContent = "SD  /  " + card.root + "  /";
    get("Toggle").textContent = unit.page ? "Remove page" : "Restore page";
    get("Move").disabled = get("Toggle").disabled = dirty;
    get("Save").disabled = !dirty;
    get("Files").textContent = [...files.keys()]
      .map((path) => [path, card.read(path)])
      .filter(([, data]) => data)
      .map(
        ([path, data]) =>
          path.padEnd(17) + String(data.length).padStart(6) + " B",
      )
      .join("\n");
    status.textContent =
      message +
      (dirty ? " Save before moving the folder or changing editors." : "");
    post();
    // Discard late renders if another surface has already changed the state.
    stopPreview();
    rendered = null;
    get("Play").disabled = true;
    const request = ++renderId;
    clearTimeout(timer);
    get("Checksum").textContent = "Rendering revision " + s.revision + "…";
    timer = setTimeout(async () => {
      try {
        const { crc32, pcm, peak } = await probe(unit);
        if (request !== renderId) return;
        rendered = pcm;
        draw(pcm);
        get("Play").disabled = false;
        get("Checksum").textContent =
          "PCM16  ·  Peak " + peak + "  ·  CRC32 " + crc32;
      } catch (e) {
        if (request === renderId) get("Checksum").textContent = e.message;
      }
    }, 65);
  }
  function editor() {
    get("Source").textContent = unit.page
      ? "SD editor · EDITOR.HTM"
      : "Flash editor · " +
        new Blob([tiny]).size.toLocaleString("en-US") +
        " B";
    get("Reason").textContent = unit.fallback + ".";
    get("Fallback").hidden = !!unit.page;
    frame.classList.toggle("tiny", !unit.page);
    // Only the generated reference and the linked fallback can be displayed.
    frame.srcdoc = unit.page || tiny;
  }
  window.addEventListener("message", (e) => {
    if (e.source !== frame.contentWindow || e.origin !== "null") return;
    if (e.data === "ready" || busy || panel.hidden) {
      post();
      return;
    }
    refresh(
      unit.edit(e.data)
        ? "Editor applied."
        : "Stale or invalid edit. Current values restored.",
    );
  });
  const layout = unit.layout;
  for (const { knob, cc, key } of layout.knobs) {
    const row = document.createElement("div");
    const number = document.createElement("span");
    number.textContent = "K" + knob;
    const label = document.createElement("strong");
    label.textContent = labels[key];
    const value = document.createElement("output");
    steps.set(key, value);
    function button(direction, step, symbol) {
      const b = document.createElement("button");
      b.textContent = symbol;
      b.setAttribute("aria-label", direction + " " + labels[key]);
      b.onclick = () => {
        if (unit.panel(layout.cable, layout.status, cc, step))
          refresh("APC K" + knob + " applied.");
      };
      return b;
    }
    row.append(
      number,
      label,
      button("Decrease", layout.decrement, "−"),
      value,
      button("Increase", layout.increment, "+"),
    );
    get("Steps").append(row);
  }
  function command(id, task) {
    get(id).onclick = async () => {
      if (busy) return;
      busy = workspace.inert = true;
      try {
        await task();
      } catch (e) {
        status.textContent = e.message + ". Previous values kept.";
      } finally {
        busy = workspace.inert = false;
      }
    };
  }
  async function load(message) {
    const previous = unit;
    unit = await reopen();
    saved = JSON.stringify(unit.snapshot());
    if (!!previous.page !== !!unit.page) editor();
    refresh(message + " " + card.reads + " sectors read on remount.");
  }
  command("Save", async () => {
    card.write(cardFile, unit.save());
    await load("Saved and reopened state.json.");
  });
  command("Reload", () => load("Reloaded state.json."));
  command("Move", async () => {
    card.move(card.root === "REED" ? "NIGHT KEYS" : "REED");
    await load("Moved to " + card.root + ".");
  });
  command("Toggle", async () => {
    if (unit.page) card.remove(pageFile);
    else card.write(pageFile, files.get(pageFile));
    await load(
      unit.page ? "Page removed. Flash editor active." : "SD page restored.",
    );
  });
  get("Import").onclick = () => get("File").click();
  get("File").onchange = async (e) => {
    const f = e.target.files[0];
    e.target.value = "";
    if (!f || busy) return;
    busy = workspace.inert = true;
    try {
      if (f.size > 512) throw Error();
      const bytes = new Uint8Array(await f.arrayBuffer());
      unit = await openInstrument(
        (name) => (name === cardFile ? bytes : card.read(name)),
        reference,
      );
      refresh("Opened Reed state.");
    } catch {
      status.textContent = "Invalid Reed state. Previous values kept.";
    } finally {
      busy = workspace.inert = false;
    }
  };
  get("Export").onclick = () =>
    download(cardFile, unit.save(), "application/json");
  get("Web").onclick = () =>
    download(
      unit.page ? "Reed.html" : "Reed-flash.html",
      webCopy(unit),
      "text/html",
    );
  get("Tiny").onclick = () => download("REED.HTM", tiny, "text/html");
  for (const variant of ["Full", "Minimal"])
    get(variant).onclick = () => {
      const entries = {};
      for (const [name, bytes] of files) {
        if (name === pageFile && variant === "Minimal") continue;
        entries[card.root + "/" + name] =
          name === cardFile ? unit.save() : bytes;
      }
      download(
        card.root + "-" + variant.toLowerCase() + ".zip",
        zipSync(entries, { mtime: new Date(2026, 11, 21) }),
        "application/zip",
      );
    };
  for (const fault of ["Version", "Path", "Sample"])
    command(fault, async () => {
      // Give each test a separate disposable card. No writes to the live card.
      const candidate = new Map(
        [...files.keys()].map((k) => [k, card.read(k)]).filter(([, v]) => v),
      );
      if (fault === "Sample")
        candidate.get(reference.assets.sample.path)[2000] ^= 1;
      else {
        const bad = structuredClone(reference);
        if (fault === "Version") bad.version++;
        else bad.assets.sample.path = "../Reed.sf2";
        candidate.set(manifest, new TextEncoder().encode(JSON.stringify(bad)));
      }
      const copy = await volume(candidate);
      await openInstrument(copy.read, reference);
      status.textContent = "Unexpected result. Damaged copy passed preflight.";
    });
  const { full, minimal } = costs;
  const ms = (x) => (x.throughFirstBlock.median / 1000).toFixed(3);
  get("Cost").textContent =
    "The default folder uses " +
    full.bytes.toLocaleString("en-US") +
    " bytes with the page and " +
    minimal.bytes.toLocaleString("en-US") +
    " without. On the host, median time from mount to the first 64 frames was " +
    ms(full) +
    " ms and " +
    ms(minimal) +
    " ms respectively, over 51 trials per layout. Physical SD timing is unmeasured.";
  editor();
  refresh("Simulated FAT16 card ready. Edits update the two-bar preview.");
  workspace.inert = false;
}
