import { travelDesk } from "../r146/studio.js";
import { pcmPreview } from "./sound.js";
import midi from "../r139/midi.txt?raw";
import measured from "../r139/runs.txt?raw";
import "./pizero.css";

const panel = document.getElementById("r139");
const names = ["Tide", "Straight", "Octaves", "Dense", "Loop", "Small"];
const labels = [
  "48 kHz stereo · PCM24",
  "48 kHz stereo · PCM16",
  "Stereo · 3 pitches",
  "Stereo · 5 pitches",
  "12 kHz mono · pinned",
  "12 kHz mono · 3 pitches",
];
const scores = [
  "Simultaneous · 128 KiB",
  "Staggered · 128 KiB",
  "Shared region · 128 KiB",
  "Ten split crossings · 128 KiB",
  "Simultaneous · 16 KiB",
  "Live USB MIDI · 128 KiB",
];
function parse(table) {
  const [header, ...lines] = table.trim().split("\n");
  const fields = header.split(" ");
  return lines.map((line) => {
    const values = line.split(" ");
    return Object.fromEntries(
      fields.map((f, i) => [
        f,
        f === "expected" ? values[i] : Number(values[i]),
      ]),
    );
  });
}
const rows = parse(measured);
const usb = parse(midi).map((x) => {
  const match = rows.find(
    (y) =>
      y.patch === x.patch && y.pages === 64 && y.mode === 0 && y.n === x.notes,
  );
  return {
    ...x,
    n: x.notes,
    mode: 0,
    expected: match.expected,
    clean: x.passed,
    live: true,
  };
});
const ms = (n) => (n / 1000).toFixed(2) + " ms";
const format = (n) => n.toLocaleString("en-US");
let leave;
export function piView(show) {
  panel.hidden = !show;
  if (show && !leave) leave = init();
  if (!show) leave?.();
}

function init() {
  panel.innerHTML = `
    <div class="bankIntro bankRow"><div>
      <div class="tag">R139 &nbsp; / &nbsp; RP2040-PiZero</div>
      <h2 id="piTitle">How many notes can Tide hold?</h2>
      <p>The PiZero built five presets on microSD in 61.16 seconds. Dense held four notes in the timed test, but a live four-note chord ran out of data. Try two notes for stereo.</p>
    </div><a class="octLink" href="#r142">Prepare higher octaves →</a></div>
    <div class="piGrid">
      <section class="piResults" aria-label="Measured trials">
        <label for="piProfile">On-board score and cache</label>
        <select id="piProfile"></select>
        <p id="piPattern"></p>
        <div id="piRows"></div>
        <div class="piKey"><span>✓ Clean</span><span>× Missed</span><span>· Untested</span></div>
      </section>
      <section class="piDetail" aria-labelledby="piName">
        <div class="tag">Measured on microSD</div>
        <div aria-live="polite">
          <h3 id="piName"></h3>
          <p id="piStatus"></p>
          <dl id="piNumbers"></dl>
        </div>
        <div class="piListen">
          <div class="bankRow"><strong>Clean reference · 4 s</strong><button id="piPlay">Play</button></div>
          <progress id="piTime" max="4" value="0" aria-label="Reference playback"></progress>
          <p id="piNotes"></p><span id="piHint" role="status"></span>
        </div>
      </section>
    </div>
    <div class="piInfo">
      <div><h3>What counts as clean?</h3>
      <p>Every note must sound and each 1 ms block must finish on time. For timed scores we also compare the full stereo mix with the reference. One fault fails a run. At the boundary, all three trials must pass. Select a count to see the worst results across its trials.</p>
      <p>For three-note Octaves chords, refills exceeded 30 ms in two failed trials. Spacing attacks by 73 ms gave four clean notes in three runs. Timing and card conditions both matter.</p>
      <button id="piDownload">Download measurements ↓</button></div>
      <div><h3>What changed?</h3>
      <p>Octaves and Dense use filtered pitch copies. The board added 3,182,183 bytes and took 4.50 seconds to verify the files after reopening read-only. Loop keeps the entire playable region in RAM. Small trades stereo and treble for lower read demand.</p>
      <p>USB MIDI played the samples, a SoundFont and a Decent Sampler preset into RAM. Play139 sent no USB audio. Play rebuilds the generated reference locally, without card stalls or private recordings.</p></div>
    </div>
    <details class="piGuide"><summary>Earlier Play139 firmware and measurements</summary>
      <p>Keep USB serial open at 115200 baud with LF endings. Send <code>open</code> and wait for <code>ok=1</code>. Send <code>play 3</code> for Dense. Play middle C over USB MIDI, hold it and send <code>meter</code>. Release it and check again for zero active voices. Send <code>off</code> to close the card session.</p>
      <p>The read-only build uses 109,052 bytes of flash and 241,952 bytes of static RAM including the second core’s stack. Adding guarded Prepare to that build costs 19,504 bytes of flash and 8,404 bytes of static RAM. The board used a separate one-shot image for the write.</p>
    </details>`;
  travelDesk(panel);
  const by = (id) => panel.querySelector("#pi" + id);
  const profile = by("Profile");
  for (const [i, title] of scores.entries()) {
    if (
      i === 5 ||
      rows.some((x) => x.pages === (i === 4 ? 8 : 64) && x.mode === i % 4)
    )
      profile.add(new Option(title, i));
  }
  let chosen, worker, rejectPending;
  function reference() {
    const row = chosen[0];
    return new Promise((resolve, reject) => {
      rejectPending = reject;
      worker ??= new Worker(new URL("../r139/worker.js", import.meta.url), {
        type: "module",
      });
      worker.onmessage = ({ data }) => {
        rejectPending = null;
        if (data.error) reject(Error(data.error));
        else resolve(data);
      };
      worker.onerror = () =>
        reject(Error("The local generator could not start."));
      worker.postMessage([row.patch, row.mode, row.n, row.expected]);
    });
  }
  const stop = pcmPreview(
    by("Play"),
    "Tide score reference",
    reference,
    (t) => {
      by("Time").value = t ?? 0;
    },
    by("Hint"),
  );
  function reset() {
    stop();
    if (rejectPending) {
      worker?.terminate();
      worker = null;
      rejectPending(Error("Stopped"));
      rejectPending = null;
    }
  }
  function select(set, button) {
    reset();
    chosen = set;
    for (const b of panel.querySelectorAll(".piCells button"))
      b.setAttribute("aria-pressed", String(b === button));
    const a = set[0],
      count = a.mode === 3 ? 10 : a.n;
    const max = (k) => Math.max(...set.map((x) => x[k]));
    const hits = set.filter((x) => x.clean).length;
    by("Name").textContent =
      names[a.patch] + " · " + count + (count === 1 ? " note" : " notes");
    by("Status").textContent =
      hits +
      " of " +
      set.length +
      " clean" +
      (hits === set.length
        ? a.live
          ? " · All notes released"
          : " · Reference matched"
        : max("starve")
          ? " · Sample data ran out"
          : max("late")
            ? " · Deadline missed"
            : " · Reference mismatch");
    by("Numbers").replaceChildren();
    for (const [label, value] of [
      ["Peak voices", max("peak")],
      ...(a.live
        ? [
            ["MIDI note-offs", max("off")],
            ["Still active", max("active")],
            ["Sample peak", format(max("level"))],
            ["Longest render", ms(max("max"))],
          ]
        : [
            ["Streaming voices", max("cursors")],
            ["Preload", ms(max("preload"))],
            [
              "Mixer + scheduling",
              (
                Math.max(...set.map((x) => x.render + x.schedule)) / 40000
              ).toFixed(1) + "%",
            ],
            ["Refill p95", max("reads") ? ms(max("p95")) : "Resident"],
          ]),
      ["Longest refill", ms(max("worst"))],
      ["Streamed", format(max("bytes")) + " B"],
      ["Starved blocks", format(max("starve"))],
      ["Late blocks", format(max("late"))],
    ]) {
      const dt = document.createElement("dt"),
        dd = document.createElement("dd");
      dt.textContent = label;
      dd.textContent = value;
      by("Numbers").append(dt, dd);
    }
    const keys =
      a.mode === 3
        ? [60, 61, 66, 67, 72, 73, 78, 79, 84, 90]
        : a.mode === 2
          ? [48, 49, 50, 51, 52, 53, 54, 55]
          : [60, 72, 84, 55, 67, 79, 63, 77];
    by("Notes").textContent = "MIDI " + keys.slice(0, count).join(" · ");
    by("Hint").textContent = "";
  }
  function draw() {
    const i = Number(profile.value),
      mode = i === 5 ? 0 : i % 4;
    const shown =
      i === 5
        ? usb
        : rows.filter((x) => x.mode === mode && x.pages === (i === 4 ? 8 : 64));
    by("Pattern").textContent =
      i === 5
        ? "USB notes with pedal. Live checks count attacks, faults and releases. Play uses the same keys with ideal timing."
        : [
            "Add notes together, beginning with C4, C5 and C6.",
            "The same keys arrive 73 ms apart.",
            "C3 through G3 draw on a single sample at different speeds.",
            "Ten notes cross the pitch boundaries with the pedal held through the first releases.",
          ][mode];
    const grid = by("Rows");
    grid.replaceChildren();
    let first, preferred;
    for (const patch of [0, 1, 2, 3, 5, 4]) {
      const group = shown.filter((x) => x.patch === patch);
      if (!group.length) continue;
      const line = document.createElement("div");
      line.className = "piLine";
      line.innerHTML =
        "<div><strong>" +
        names[patch] +
        "</strong><small>" +
        labels[patch] +
        "</small></div>";
      const cells = document.createElement("div");
      cells.className = "piCells";
      for (let n = 1; n <= (mode === 3 ? 1 : 8); n++) {
        const set = group.filter((x) => x.n === n);
        if (!set.length) {
          const blank = document.createElement("span");
          blank.textContent = "·";
          cells.append(blank);
          continue;
        }
        const b = document.createElement("button"),
          clean = set.every((x) => x.clean);
        const title = mode === 3 ? "10" : String(n);
        b.textContent = title + (clean ? " ✓" : " ×");
        b.className = clean ? "pass" : "miss";
        b.setAttribute(
          "aria-label",
          names[patch] +
            ", " +
            title +
            (title === "1" ? " note, " : " notes, ") +
            (clean ? "clean" : "missed"),
        );
        b.onclick = () => select(set, b);
        cells.append(b);
        first ??= b;
        if (patch === (i === 0 ? 3 : 2) && clean) preferred = b;
      }
      line.append(cells);
      grid.append(line);
    }
    (preferred ?? first).click();
  }
  profile.onchange = draw;
  by("Download").onclick = () => {
    const a = document.createElement("a");
    a.href = URL.createObjectURL(
      new Blob([measured, "\nLive USB MIDI\n", midi], { type: "text/plain" }),
    );
    a.download = "mMedia-R139.txt";
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 10000);
  };
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) reset();
  });
  window.addEventListener("pagehide", reset);
  draw();
  return () => {
    reset();
    worker?.terminate();
    worker = null;
  };
}
