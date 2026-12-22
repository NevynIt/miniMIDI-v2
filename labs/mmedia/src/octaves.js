import { pcmPreview } from "./sound.js";
import { draw } from "./usb.js";
import "./octaves.css";
import rows from "../r142/results.txt?raw";
import fidelity from "../r142/fidelity.txt?raw";
import sizes from "../r142/links.txt?raw";
import digest from "../r142/sha256.txt?raw";

const panel = document.getElementById("r142");
const get = (id) => document.getElementById("oct" + id);
const fmt = (n) => n.toLocaleString("en-US");
const delta = (n) => (n < 0 ? "−" : "+") + fmt(Math.abs(n)) + " B";
const notes = ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"];
function pitch(k) {
  return notes[k % 12] + (Math.floor(k / 12) - 1);
}
let leave;
export function octaveView(show) {
  panel.hidden = !show;
  if (show && !leave) leave = init();
  if (!show) leave?.();
}
const builtins = [
  ["Dusk · SoundFont 2", "Light.sf2", 2],
  ["Dusk · loose PCM16", "Dusk.dspreset", 0],
  ["Tide · stereo PCM24", "Tide.dspreset", 0],
  ["Switch · velocity layers", "Light.sf2", 1],
  ["Lantern · stereo loops", "Light.sf2", 3],
  ["Wood · short hit", "Wood.dspreset", 0],
];
function lane(id, label) {
  return (
    '<article id="octLane' +
    id +
    '"><div class="bankRow"><h3>' +
    label +
    '</h3><span id="octState' +
    id +
    '"></span><button id="octPlay' +
    id +
    '" disabled></button></div>' +
    '<div class="octPlot"><canvas role="img" aria-label="Awaiting render" width="1200" height="288" id="octWave' +
    id +
    '"></canvas><i hidden id="octCursor' +
    id +
    '"></i></div>' +
    '<div id="octRate' +
    id +
    '" class="octRate"></div><dl class="octData" id="octData' +
    id +
    '"></dl></article>'
  );
}
function init() {
  panel.innerHTML = `
  <div class="bankIntro bankRow"><div><div class="tag">R142 &nbsp; / &nbsp; SAMPLE PREPARATION</div>
  <h2 id="octTitle">Prepare higher octaves</h2>
  <p>Trade space for smoother high notes. Try Dusk at C5, then compare the long stereo tail of Tide.</p></div>
  <a class="octLink" href="#r134">← USB sample player</a></div>
  <div class="octCard">
  <div class="octGrid">
  <label>Instrument<select id="octSource"></select></label>
  <label>Pitch copies<select id="octLevels">
    <option value="base">Base only</option><option value="one">+12 semitones</option>
    <option selected value="octaves">+12 and +24</option><option value="nearest">+12 and +24 · nearest root</option>
    <option value="dense">Every 6 semitones to +24</option></select></label>
  <label>Output<select id="octFormat">
    <option value="keep">Keep rate, depth and channels</option>
    <option value="16">PCM16 only</option><option value="rate">22,050 Hz cap only</option>
    <option value="mono">Mono mix only</option>
    <option value="compact">22,050 Hz · mono PCM16</option><option value="small">12,000 Hz · mono PCM16</option>
    <option value="slow">11,025 Hz · mono PCM16</option></select></label>
  <label>Copy budget<select id="octBudget">
    <option value="192">192 KiB</option><option value="256">256 KiB</option><option value="512">512 KiB</option>
    <option value="1024">1 MiB</option><option selected value="4096">4 MiB</option><option value="16384">16 MiB</option><option value="65536">64 MiB</option></select></label>
  </div>
  <div class="bankChoice octFiles">
  <input id="octFile" type="file" accept=".sf2" hidden>
  <input id="octFolder" type="file" webkitdirectory multiple hidden>
  <button id="octPick">Open SoundFont</button><button id="octDir">Open preset folder</button>
  <label id="octProgram" hidden>Preset number <input type="number" min="1" value="1" id="octOrdinal"></label>
  <span id="octInfo"></span>
  </div>
  <div class="bankRow octEstimate"><div><strong id="octSpace">Reading instrument…</strong>
  <p id="octCost"></p></div>
  <div class="bankChoice"><button class="octPrimary" id="octMake" disabled>Prepare</button>
  <button id="octCancel" hidden>Cancel</button><button id="octSave" disabled>Download copy ↓</button></div></div>
  <div id="octMap"></div><div id="octAdvice"></div>
  <p id="octStatus" role="status"></p></div>
  <div class="bankDeck">
  <div class="octGrid octPerformance">
  <label>Performance<select id="octScore"><option value="0">Hold one note</option>
    <option value="1">Three octaves in turn</option><option value="2">Octave chord</option>
    <option value="3">Bend ±2 under pedal</option><option value="4">Major triad</option><option value="5">Velocity 79 / 80</option>
    <option value="6">Board chord</option><option value="7">Board stagger</option>
    <option value="8">Shared region</option><option value="9">Cross the splits</option></select></label>
  <label id="octCountField" hidden>Notes<select id="octCount"></select></label>
  <label id="octKeyField">First key<select id="octKey"></select></label>
  <label>Velocity<input type="number" min="1" max="127" value="99" id="octVelocity"></label>
  <label>Read profile<select id="octSpeed"><option value="34">34 ms · USB</option><option value="68">68 ms · slow USB</option>
    <option value="stall">34 ms · one 130 ms stall</option><option value="sd">SD trace · R138</option>
    <option value="0">0 ms · fidelity check</option></select></label>
  </div>
  <div class="bankRow octCache"><label>16 KiB cache<select id="octRolling">
  <option value="3">5 start / 3 refill pages</option><option value="4">4 start / 4 refill pages</option>
  <option selected value="5">3 start / 5 refill pages</option><option value="6">2 start / 6 refill pages</option><option value="7">1 start / 7 refill pages</option></select></label>
  <p id="octEvents" hidden></p></div>
  <div class="octLanes">${lane(0, "A · Original")}${lane(1, "B · Prepared")}</div>
  <div class="bankRow"><p id="octVerdict"></p><div class="usbLegend"><span>Audio</span><span>Read</span><span>Gap</span></div></div>
  <p id="octSound" role="status"></p>
  </div>
  <div class="octNotes">
  <p><strong>Local simulation</strong> · R134 renders both sides at 48 kHz with the same keys and 16 KiB sample cache. One request of up to 2 KiB runs at a time. The simulation never accesses a device.</p>
  <details><summary>Which setting should I use?</summary>
  <p>For Dusk, keep the format. With 192 KiB, use the base and stay near middle C. With 256 KiB, add one octave for C5. With 512 KiB, add both for C6. At 68 ms try 11,025 Hz mono. Short hits and resident loops often work best without extra copies.</p>
  <p>For Tide, play the stereo original at 0 ms to compare tone. At 34 ms try both octaves with 22,050 Hz mono PCM16 for one voice, or 12,000 Hz at a 256 KiB budget. You lose stereo width and treble. For stereo at full rate, preload or use faster storage. Test chords separately.</p>
  <p>Filtered levels start immediately above each root. Nearest root preserves more treble below the split, but may miss early reads. Six-semitone steps put more pressure on the shared attack cache. A bend changes the step of an existing voice and keeps its selected sample.</p></details>
  <details><summary>What the tests found</summary>
  <p>At 34 ms, the two-octave Dusk copy played all 37 solo keys cleanly. Nearest root passed 27 and six-semitone spacing passed 6. The attack cache shrinks as you add regions. One delayed refill of 130 ms still cost the two-octave version 21 blocks at C5.</p>
  <p>With zero read delay the prepared Dusk chord still missed 19 blocks. Seven refill pages let the player look ahead for all three voices. This fixed that chord, but left too little attack audio for a 34 ms solo. Keep five refill pages for the USB example.</p>
  <p>Tide at C6 needs 1,152,000 B/s. Pitch copies alone bring this to 288,000 B/s. PCM16 brings it to 192,000 B/s. Both 22,050 Hz and 12,000 Hz mono PCM16 passed solo. The 12,000 Hz copy needed just 24,000 B/s and played one simultaneous or two staggered notes in the board score. A resident loop passed all eight.</p>
  <p>At C5 and C6 the filter reduced the test signal’s folded 15.5 kHz component by about 90 dB. At C♯4 the octave copy also removes that treble. Try the nearest root for bright sounds with fast storage. Dusk’s measured fundamental stayed within 0.1 cent on five test keys.</p>
  <p>The portable Prepare command uses 5,716 bytes of scratch memory. The matched set adds 3,182,183 bytes to Tide. Board preparation and playback here are digital simulations. Hardware measurements belong to the separate player trials.</p>
  <button id="octReport">Download measurements ↓</button></details>
  <details><summary>How the copy and measurements work</summary><p>Choose an uncompressed PCM16 SoundFont or a folder with loose Decent Sampler presets and PCM16 or PCM24 WAVs. Files stay in this browser. Each download contains a separate Prepared.dspreset and relative Waves folder. Unzip together. Only export material you may use.</p>
  <p>Space includes WAV headers and the preset, before ZIP packaging and disk allocation. Changes are relative to the selected preset repacked alone. Processing stops at 64 MiB per copy, 23 WAVs or 32 regions. Unsupported mappings are flagged. The reader plays the upper 16 bits of PCM24.</p>
  <p>Demand estimates uncached PCM for the first attack at three pitches. The trace shows actual refills. The stall replaces refill eight. The SD profile replays 256 measured loaded sequential reads, rounded up to the next millisecond. Setup estimates charge the first delay for each metadata and preload read. Counts exclude directory access and processor time. Misses count 64-frame render blocks with missing samples.</p></details>
  </div>`;
  for (let n = 1; n <= 8; n++) get("Count").add(new Option(String(n), n));
  get("Report").onclick = () => {
    const a = document.createElement("a");
    a.href = URL.createObjectURL(
      new Blob(
        [
          "mMedia R142 · digital simulations. No hardware runs.\n",
          rows,
          "\n",
          fidelity,
          "\n",
          sizes,
          "\nTide test files\n",
          digest,
        ],
        { type: "text/plain" },
      ),
    );
    a.download = "mMedia-R142.txt";
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 10000);
  };
  const controls = [
    "Count",
    "Rolling",
    "Source",
    "Levels",
    "Format",
    "Budget",
    "Ordinal",
    "Score",
    "Key",
    "Velocity",
    "Speed",
    "Dir",
    "Pick",
  ];
  const file = get("Source"),
    status = get("Status");
  for (const [i, [name]] of builtins.entries()) file.add(new Option(name, i));
  for (let k = 0; k < 128; k++)
    get("Key").add(new Option(pitch(k) + " · " + k, k));
  get("Key").value = "72";
  let worker,
    selection = [],
    local,
    stats,
    runs = [],
    busy = false;
  const stops = [0, 1].map((i) =>
    pcmPreview(
      get("Play" + i),
      i ? "prepared copy" : "original sample",
      () => runs[i],
      (t) => {
        const bar = get("Cursor" + i);
        bar.hidden = t === null;
        if (t !== null) bar.style.left = 25 * t + "%";
      },
      get("Sound"),
    ),
  );
  for (let i = 0; i < 2; i++)
    get("Play" + i).addEventListener("click", () => stops[1 - i](), true);
  function halt() {
    stops.forEach((stop) => stop());
  }
  function budget() {
    return 1024 * Number(get("Budget").value);
  }
  function lock(value) {
    busy = value;
    for (const id of controls) get(id).disabled = value;
    const mode = Number(get("Score").value);
    get("Velocity").disabled = value || mode >= 5;
    get("KeyField").hidden = mode >= 6 && mode < 9;
    get("Key").disabled = value || mode === 9;
    get("CountField").hidden = mode < 6 || mode === 9;
    get("Events").hidden = mode < 5;
    const notes =
      mode === 8
        ? [48, 49, 50, 51, 52, 53, 54, 55]
        : [60, 72, 84, 55, 67, 79, 63, 77];
    get("Events").textContent =
      mode === 5
        ? "Eight attacks alternate velocities 79 and 80."
        : mode === 9
          ? "Ten keys from C4 to F♯6 cross each split at velocity 48."
          : notes
              .slice(0, Number(get("Count").value))
              .map(pitch)
              .join(" · ") +
            " at velocity 32" +
            (mode === 7 ? " · 73 ms apart" : " · together");
    get("Cancel").hidden = !busy;
    get("Make").disabled =
      busy || !stats || stats.total > Math.min(stats.limit, budget());
    get("Save").disabled = busy || !runs[1];
    for (let i = 0; i < 2; i++) get("Play" + i).disabled = busy || !runs[i];
  }
  function showPlan(data) {
    stats = data.stats;
    const { total, before, base, zones, files, fit, board } = stats;
    const z = zones[0];
    get("Info").textContent =
      data.title +
      " · " +
      files +
      " WAVs · " +
      zones.length +
      " regions" +
      (data.warnings.length ? " · R134 plays the upper 16 bits" : "");
    get("Space").textContent = fmt(total) + " B for a separate copy";
    get("Cost").textContent =
      "Repacked base " +
      fmt(before) +
      " B  ·  Format " +
      delta(base - before) +
      "  ·  Pitch copies " +
      delta(total - base);
    const map = get("Map");
    map.replaceChildren();
    for (const { lo, hi, root, low, high } of zones) {
      const label = document.createElement("span");
      label.textContent = pitch(lo) + "–" + pitch(hi) + " → " + pitch(root);
      if (low > 1 || high < 127) label.textContent += " · v" + low + "–" + high;
      map.append(label);
    }
    const short = total > budget();
    get("Advice").textContent = short
      ? "Over budget. " +
        (fit.length
          ? "Fits at this format · " + fit.join(", ")
          : "Try a smaller format or raise the budget.")
      : fmt(z.rate) +
        " Hz · " +
        (z.channels === 1 ? "mono" : "stereo") +
        " PCM" +
        z.bits +
        " on first region · " +
        (board === files
          ? "miniMIDI PCM16 converter"
          : board
            ? "Mixed conversion paths"
            : "Local high-resolution filter");
    get("Advice").classList.toggle("octWarn", short);
  }
  function laneResult(i, r) {
    const c = get("Wave" + i),
      grid = get("Data" + i);
    grid.replaceChildren();
    get("Lane" + i).classList.toggle("octEmpty", !r);
    const state = get("State" + i);
    state.classList.toggle("usbWarning", !!r?.missing || !!r?.clipped);
    if (!r) {
      state.textContent = i ? "Awaiting copy" : "";
      get("Rate" + i).textContent = i
        ? "Choose Prepare to render the same performance."
        : "";
      c.getContext("2d").clearRect(0, 0, c.width, c.height);
      c.setAttribute("aria-label", "Awaiting render");
      return;
    }
    draw(r, c);
    state.textContent = !r.attacks
      ? "No matching key"
      : r.missing
        ? fmt(r.starved) + " missed blocks"
        : r.clipped
          ? "Clipping"
          : r.reads
            ? "No gaps"
            : "Preloaded";
    const k = r.firstKey;
    get("Rate" + i).textContent =
      r.rates
        .map((rate, n) => pitch(k + 12 * n) + " " + fmt(rate))
        .filter((_, i) => k + 12 * i <= 127)
        .join("  /  ") + " B/s";
    for (const [name, value] of [
      ["Ready", fmt(r.setup / 1000) + " ms"],
      ["PCM ready", fmt(r.preload) + " B"],
      ["After start", fmt(r.bytes) + " B"],
      ["Refills", fmt(r.reads)],
      ["Lost frames", fmt(r.missing)],
      ["Peak voices", r.peak],
      ["Reads after 1 s", fmt(r.late)],
      ["Missed blocks", fmt(r.starved)],
      ["Clips", fmt(r.clipped)],
    ]) {
      const el = document.createElement("div");
      el.innerHTML = "<dt>" + name + "</dt><dd>" + value + "</dd>";
      grid.append(el);
    }
  }
  function results(data) {
    runs = data.runs;
    runs.forEach((r, i) => laneResult(i, r));
    const [a, b] = runs;
    get("Verdict").textContent = !b
      ? "Prepare a copy for a matched A/B."
      : !a.attacks || !b.attacks
        ? "Choose a mapped key and velocity."
        : b.missing
          ? get("Speed").value === "0"
            ? "The cache runs out even at zero delay. Try seven refill pages for three voices."
            : "The copy still has gaps. Try fewer voices, lower rates or preload."
          : b.clipped || b.dropped || b.steals
            ? "Check level and voice limits."
            : a.missing
              ? "The copy clears " +
                fmt(a.starved) +
                " missed blocks on this phrase."
              : "Both renders have uninterrupted audio.";
    status.textContent = b
      ? "R134 reopened the copy. " +
        (data.clipped
          ? fmt(data.clipped) + " filtered samples clipped."
          : "Unzip it with the Waves folder.")
      : "";
  }
  function failed(message) {
    stats = null;
    runs = [];
    halt();
    laneResult(0, null);
    laneResult(1, null);
    for (const id of ["Map", "Info", "Space", "Cost", "Advice", "Verdict"])
      get(id).replaceChildren();
    status.classList.add("octWarn");
    status.textContent = message;
    lock(false);
  }
  function message({ data }) {
    if (data.error) return failed(data.error);
    if (data.meta) {
      get("Program").hidden = data.meta.count < 2;
      get("Ordinal").max = data.meta.count;
      return;
    }
    if (data.stats) return showPlan(data);
    if (data.step) {
      status.textContent =
        "Filtering WAV " + data.step + " of " + data.count + "…";
      return;
    }
    if (data.archive) {
      const a = document.createElement("a");
      a.href = URL.createObjectURL(
        new Blob([data.archive], { type: "application/zip" }),
      );
      a.download = "Prepared.zip";
      a.click();
      setTimeout(() => URL.revokeObjectURL(a.href), 10000);
      status.textContent = "Download ready. Unzip the folder together.";
    } else results(data);
    lock(false);
  }
  function request(action) {
    if (busy) return;
    status.classList.remove("octWarn");
    halt();
    if (action === "open" || !worker) {
      action = "open";
      worker?.terminate();
      worker = new Worker(new URL("../r142/worker.js", import.meta.url), {
        type: "module",
      });
      worker.onmessage = message;
      worker.onerror = () =>
        failed(
          "The local reader could not start. Reopen this page in a current browser.",
        );
    }
    const i = Number(file.value),
      isLocal = i >= builtins.length;
    const path = isLocal ? selection[i - builtins.length] : builtins[i][1];
    const ordinal = Number(get("Ordinal").value) - 1;
    const settings = {
      levels: get("Levels").value,
      format: get("Format").value,
      budget: budget(),
    };
    const phrase = {
      key: Number(get("Key").value),
      velocity: Number(get("Velocity").value),
      mode: Number(get("Score").value),
      rolling: Number(get("Rolling").value),
      notes: Number(get("Score").value) >= 6 ? Number(get("Count").value) : 3,
      speed: get("Speed").value,
    };
    if (action === "open" || action === "plan") {
      stats = null;
      runs = [];
    }
    lock(true);
    status.textContent =
      action === "prepare"
        ? "Preparing a separate copy…"
        : action === "zip"
          ? "Packing files…"
          : "Rendering locally…";
    worker.postMessage({
      action,
      settings,
      path,
      ordinal,
      phrase,
      files: isLocal && action === "open" ? local : undefined,
    });
  }
  function open() {
    const i = Number(file.value);
    get("Ordinal").value = String(1 + (builtins[i]?.[2] ?? 0));
    get("Program").hidden = true;
    request("open");
  }
  function picked(e) {
    const map = new Map();
    for (const f of e.target.files) {
      const p = f.webkitRelativePath || f.name;
      if (!/\.(?:sf2|dspreset|wav)$/i.test(p)) continue;
      if (map.has(p)) return failed("This folder contains duplicate paths.");
      map.set(p, f);
    }
    e.target.value = "";
    const paths = [...map.keys()].filter((p) => /\.(?:sf2|dspreset)$/i.test(p));
    if (!paths.length)
      return failed(
        "Choose a SoundFont or a folder with loose presets and their WAVs.",
      );
    local = map;
    selection = paths;
    file.length = builtins.length;
    for (const path of paths) file.add(new Option(path, file.length));
    file.value = String(builtins.length);
    open();
  }
  get("Pick").onclick = () => get("File").click();
  get("Dir").onclick = () => get("Folder").click();
  get("File").onchange = get("Folder").onchange = picked;
  get("Source").onchange = open;
  get("Ordinal").onchange = () => {
    if (!get("Ordinal").checkValidity() || !get("Ordinal").value)
      get("Ordinal").value = "1";
    request("open");
  };
  for (const id of ["Levels", "Budget", "Format"])
    get(id).onchange = () => request(stats ? "plan" : "open");
  for (const id of ["Speed", "Score", "Velocity", "Key", "Count", "Rolling"])
    get(id).onchange = () => {
      if (!get("Velocity").checkValidity() || !get("Velocity").value)
        get("Velocity").value = "99";
      if (id === "Score" && [1, 2, 6, 7, 8, 9].includes(Number(get(id).value)))
        get("Key").value = "60";
      request(stats ? "render" : "open");
    };
  get("Make").onclick = () => request("prepare");
  get("Save").onclick = () => request("zip");
  function cancel() {
    worker?.terminate();
    worker = null;
    failed("Cancelled. Change a setting to start again.");
  }
  get("Cancel").onclick = cancel;
  window.addEventListener("pagehide", halt);
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) halt();
  });
  open();
  return () => {
    halt();
    if (busy) cancel();
  };
}
