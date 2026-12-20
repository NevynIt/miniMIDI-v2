import { zipSync } from "fflate";
import { assemble, verify } from "../r46/project.js";
import { render } from "../r46/render.js";
import reference from "../r46/manifest.json" with { type: "json" };
import events from "../r46/events.json?raw";
import setup from "../r46/setup.lua?raw";
import license from "../LICENSE?raw";
import scoreURL from "../r46/song.sqc?url&inline";
import indexURL from "../r46/set.mmi?url&inline";
import "./night.css";

const panel = document.getElementById("r46");
const get = (id) => document.getElementById("night" + id);
const play = get("Play"),
  cursor = get("Cursor"),
  status = get("Status");
const { song } = reference;
const duration = song.endFrameExclusive / song.frameRate;

// Draw actual downbeats and attacks, including the rest before the opening chord.
const svg = panel.querySelector("svg");
function rect(x, y, w, h, fill) {
  const box = document.createElementNS(svg.namespaceURI, "rect");
  for (const [k, v] of Object.entries({
    x,
    y,
    width: w,
    height: h,
    fill,
    rx: 1,
  }))
    box.setAttribute(k, v);
  svg.append(box);
}
for (let i = 0; i < 8; i++) rect(i * 80, 0, 78, 64, "#ffffff0d");
for (const [frame, track, status, key] of JSON.parse(events)) {
  if ((status & 240) !== 144) continue;
  const x = (frame / song.endFrameExclusive) * 640;
  const y =
    track === 0
      ? 14 - (key - 50)
      : track === 1
        ? 36 - (key - 65) * 0.8
        : 60 - (key - 36);
  rect(x, y, [10, 7, 3][track], 3, ["#88dfc7", "#ffcf64", "#ff967d"][track]);
}

async function bundled() {
  const [score, index] = await Promise.all(
    [scoreURL, indexURL].map(
      async (url) => new Uint8Array(await (await fetch(url)).arrayBuffer()),
    ),
  );
  const files = assemble({
    [song.path]: score,
    [song.reference]: events,
    [reference.index]: index,
    [reference.setup]: setup,
    [reference.license]: license,
  });
  return { files, performance: await verify(files) };
}

function download(name, data, type) {
  const a = document.createElement("a");
  a.download = name;
  a.href = URL.createObjectURL(new Blob([data], { type }));
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 10000);
}

get("Download").onclick = async () => {
  try {
    const { files } = await bundled();
    const entries = {};
    for (const [path, file] of files)
      entries[reference.name + "/" + path] = new Uint8Array(
        await file.arrayBuffer(),
      );
    download(
      "NIGHT 8.zip",
      zipSync(entries, { mtime: new Date(2026, 11, 20) }),
      "application/zip",
    );
    status.textContent =
      "NIGHT 8.zip · All 17 files verified against the included manifest.";
  } catch (e) {
    status.textContent = e.message;
  }
};
get("Manifest").onclick = () =>
  download(
    "manifest.json",
    JSON.stringify(reference, null, 2) + "\n",
    "application/json",
  );
const picker = get("Files");
get("Check").onclick = () => picker.click();
picker.onchange = async () => {
  const files = new Map();
  for (const file of picker.files)
    files.set(file.webkitRelativePath.split("/").slice(1).join("/"), file);
  picker.value = "";
  try {
    const { project } = await verify(files);
    status.textContent =
      project.name +
      " · 17 files verified. All 12 sample sources match set.mmi.";
  } catch (e) {
    status.textContent = e.message;
  }
};

let audio, node, raf;
function stop() {
  cancelAnimationFrame(raf);
  if (node) {
    node.onended = null;
    node.stop();
    node.disconnect();
    node = null;
  }
  audio?.close();
  audio = null;
  play.textContent = "▶ Play";
  play.setAttribute("aria-label", "Play NIGHT 8");
  cursor.hidden = true;
  get("Time").textContent = "0:00 / 0:15";
}
play.onclick = async () => {
  if (audio) return stop();
  status.textContent = "";
  try {
    const ctx = (audio = new AudioContext());
    play.textContent = "■ Stop";
    play.setAttribute("aria-label", "Stop NIGHT 8");
    await ctx.resume();
    const { performance } = await bundled();
    const { pcm } = await render(performance);
    if (audio !== ctx) return;
    const buffer = ctx.createBuffer(2, pcm[0].length, song.frameRate);
    pcm.forEach((samples, i) => {
      const dest = buffer.getChannelData(i);
      for (let j = 0; j < samples.length; j++) dest[j] = samples[j] / 65536;
    });
    node = ctx.createBufferSource();
    node.buffer = buffer;
    node.connect(ctx.destination);
    node.onended = stop;
    const start = ctx.currentTime;
    node.start(start);
    cursor.hidden = false;
    function tick() {
      const t = Math.min(duration, ctx.currentTime - start);
      cursor.style.left = (100 * t) / duration + "%";
      get("Time").textContent =
        "0:" + String(Math.floor(t)).padStart(2, "0") + " / 0:15";
      raf = requestAnimationFrame(tick);
    }
    tick();
  } catch (e) {
    stop();
    status.textContent = e.message;
  }
};
export function nightView(visible) {
  panel.hidden = !visible;
  if (!visible) stop();
  if (visible && location.hash === "#r46") get("Details").open = true;
}
window.addEventListener("pagehide", stop);
