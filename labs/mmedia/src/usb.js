import { zipSync, strToU8 } from "fflate";
import license from "../LICENSE?raw";
import { pcmPreview } from "./sound.js";
import { openExamples } from "../r134/read.js";
import { examples, labExample } from "../r134/originals.js";
import "./usb.css";

const panel = document.getElementById("r134");
const get = (id) => document.getElementById("usb" + id);
const number = (n) => n.toLocaleString("en-US");
const notes = [
  "Twelve strikes move from B3 to G4 and finish with a fast roll.",
  "B3 plays felt. At C4, velocity 79 plays wood and 80 adds a wire layer.",
  "At middle C, the 3.5 second tail needs fresh samples. Try 68 ms, then drop an octave.",
  "A three-note chord holds on the pedal. Both stereo layers loop inside the cached starts.",
];
let stop;
export function usbView(show) {
  panel.hidden = !show;
  if (!show) stop?.();
  else if (!stop) {
    try {
      stop = init();
    } catch (error) {
      panel.textContent = "The reader could not start. " + error.message;
    }
  }
}
function init() {
  const render = openExamples();
  panel.innerHTML =
    '<div class="bankIntro bankRow"><div><div class="tag">R134 &nbsp; / &nbsp; ALPHA READER</div>' +
    '<h2 id="usbTitle">USB sample player</h2>' +
    "<p>Compare the same four instruments in two formats. Change the read time to hear where streaming falls behind.</p></div>" +
    '<div class="bankChoice"><a class="octLink" href="#r142">Prepare higher octaves →</a><button id="usbDownload">Download loose presets ↓</button></div></div>' +
    '<div class="bankDeck"><div class="bankRow">' +
    '<div id="usbSource" class="bankChoice" role="group" aria-label="Source format"></div>' +
    '<div id="usbDelay" class="bankChoice" role="group" aria-label="Time per read"><span>Time per read</span></div></div>' +
    '<div class="usbColumns"><div id="usbList" role="group" aria-label="Instruments"></div>' +
    '<div class="usbDetail"><div class="bankRow"><div><h3 id="usbName"></h3><span id="usbPath"></span></div>' +
    '<div id="usbPitch" class="bankChoice" role="group" aria-label="Dusk pitch"></div></div>' +
    '<div id="usbGraph"><canvas id="usbWave" width="1600" height="288" role="img"></canvas><div id="usbCursor" hidden></div></div>' +
    '<div class="bankRow"><button id="usbPlay"></button><span id="usbMode"></span>' +
    '<div class="usbLegend"><span>Audio</span><span>Read</span><span>Gap</span></div></div>' +
    '<p id="usbHint"></p><p id="usbStatus" role="status"></p></div></div>' +
    '<dl id="usbMetrics" aria-live="polite"></dl></div>' +
    '<div id="usbExplanation"><p><strong>Offline simulation</strong> · The compact C++ reader and sampler run here on generated files. No USB device is accessed.</p>' +
    "<p>One read of up to 2 KiB completes at a time. The 34 ms setting comes from an aligned USB read on Alpha. Folder lookup, seeks and other USB traffic can add delays.</p>" +
    "<details><summary>How to read the trace</summary><p>Mint shows the rendered stereo signal. Each gold tick marks a completed refill after note-on. Coral marks a render block that lacked sample data. The sampler advances through the gap.</p>" +
    "<p>Alpha’s compact profile splits 16 KiB between the starts of all regions and rolling pages. A preloaded hit fits in full. A resident loop needs only its first cycle. Dusk continues to request new source bytes.</p>" +
    '<p id="usbMore"></p><p>The download contains four Decent Sampler presets, six original WAV files and their MIT licence. Keep the Waves folder beside the presets.</p></details></div>';
  let sf = true,
    preset = 2,
    key = 60,
    delay = 34,
    run;
  const halt = pcmPreview(
    get("Play"),
    "the USB sample phrase",
    () => run,
    (t) => {
      const cursor = get("Cursor");
      cursor.hidden = t === null;
      if (t !== null)
        cursor.style.left = Math.min(100, (t * 100000) / run.ms) + "%";
    },
    get("Status"),
  );
  function choice(group, values, selected, onchange) {
    const buttons = values.map((html, i) => {
      const b = document.createElement("button");
      b.innerHTML = html;
      b.setAttribute("aria-pressed", String(i === selected));
      b.onclick = () => {
        for (const x of buttons)
          x.setAttribute("aria-pressed", String(x === b));
        onchange(i);
        refresh();
      };
      get(group).append(b);
      return b;
    });
  }
  choice("Source", ["SoundFont 2", "Decent Sampler"], 0, (i) => (sf = i === 0));
  const speeds = [0, 34, 68, 130];
  choice(
    "Delay",
    speeds.map((n) => n + " ms"),
    1,
    (i) => (delay = speeds[i]),
  );
  choice(
    "List",
    examples.map(
      ({ title, kind }, i) =>
        "<span>0" +
        (i + 1) +
        "</span><div><strong>" +
        title +
        "</strong><small>" +
        kind +
        "</small></div>",
    ),
    2,
    (i) => (preset = i),
  );
  choice("Pitch", ["C3", "C4", "C5", "C6"], 1, (i) => (key = 48 + 12 * i));
  function refresh() {
    halt();
    get("Status").textContent = "";
    run = render(
      sf,
      preset,
      preset === 3 ? 57 : preset === 2 ? key : 60,
      delay,
    );
    get("Name").textContent = examples[preset].title;
    get("Path").textContent = sf
      ? run.path + " · Bank " + run.bank + " · Program " + run.program
      : run.path + " · relative WAVs";
    get("Pitch").hidden = preset !== 2;
    get("Mode").textContent = run.missing
      ? "Stream gaps"
      : run.reads
        ? "Streaming"
        : preset === 3
          ? "Resident loop"
          : "Full preload";
    get("Mode").classList.toggle("usbWarning", !!run.missing);
    get("Hint").textContent = notes[preset];
    get("Metrics").innerHTML = [
      ["Regions", run.zones],
      ["PCM ready", number(run.preload) + " B"],
      ["After note-on", number(run.bytes) + " B"],
      ["Refills", run.reads],
      ["Missed blocks", number(run.starved)],
      ["Peak voices", run.peak],
    ]
      .map(
        ([label, n]) => "<div><dt>" + label + "</dt><dd>" + n + "</dd></div>",
      )
      .join("");
    get("More").textContent =
      number(run.metadata) +
      " metadata bytes read · " +
      number(run.index) +
      " bytes in the working index · " +
      run.loadMs +
      " ms simulated preparation · " +
      number(run.missing) +
      " missing voice frames.";
    draw(run);
  }
  get("Download").onclick = () => {
    const archive = zipSync({ "R134-Lab": labExample(strToU8(license)) });
    const a = document.createElement("a");
    a.href = URL.createObjectURL(
      new Blob([archive], { type: "application/zip" }),
    );
    a.download = "R134-Lab.zip";
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 2000);
  };
  window.addEventListener("pagehide", halt);
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) halt();
  });
  refresh();
  return halt;
}
export function draw(run, canvas = get("Wave")) {
  const g = canvas.getContext("2d");
  const w = canvas.width,
    h = canvas.height,
    axis = h / 2 - 14;
  canvas.setAttribute(
    "aria-label",
    run.ms / 1000 +
      " second stereo render, " +
      run.reads +
      " refills, " +
      run.starved +
      " missed blocks",
  );
  g.clearRect(0, 0, w, h);
  g.fillStyle = "#254c50";
  for (let n = 0; n < run.ms; n += 250) g.fillRect((n * w) / run.ms, 0, 1, h);
  g.fillRect(0, axis, w, 2);
  for (const [ms, state] of run.marks.entries()) {
    if (state & 2) {
      g.fillStyle = "#bd563f";
      g.fillRect((ms * w) / run.ms, 0, 2, h - 30);
    }
    if (state & 1) {
      g.fillStyle = "#ffcc61";
      g.fillRect((ms * w) / run.ms, h - 26, 3, 20);
    }
  }
  const stride = run.pcm[0].length / w;
  g.fillStyle = "#9de2ce";
  for (let i = 0; i < w; i += 2) {
    let lo = 0,
      hi = 0;
    for (const pcm of run.pcm)
      for (
        let j = Math.floor(stride * i);
        j < Math.floor(stride * (i + 2));
        j++
      ) {
        lo = Math.min(lo, pcm[j]);
        hi = Math.max(hi, pcm[j]);
      }
    const y = (n) => axis - 115 * Math.sign(n) * Math.sqrt(Math.abs(n) / 13000);
    g.fillRect(
      i,
      Math.max(3, y(hi)),
      2,
      Math.min(h - 34, y(lo)) - Math.max(3, y(hi)),
    );
  }
}
