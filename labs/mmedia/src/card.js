import { audio, output, soundEnabled, onSilence } from "./sound.js";
import {
  events,
  factory,
  duration,
  readPatch,
  shape,
  sampled,
  simulated,
} from "../r115/take.js";
import { keysOutput } from "../r115/usb.js";
import { readBank } from "../r98/read.js";
import sdURL from "../r98/stage/BANK.BIN?url&inline";
import "./card.css";

const panel = document.getElementById("r115");
const card = import.meta.env.MODE === "card";
const find = (id) => document.getElementById("card" + id);
let leave;
export function cardView(show) {
  panel.hidden = !show;
  if (!show) leave?.();
  else if (!leave) leave = studio();
}

function studio() {
  const local = card ? "MMEDIA.HTM" : "";
  panel.innerHTML = `
    <div class="cardLine cardOpening"><div>
      <div class="tag">${card ? "NIGHT 8 &nbsp; / &nbsp; " + document.documentElement.dataset.edition : "R115 &nbsp; / &nbsp; OFFLINE STUDIO"}</div>
      <h2 id="cardTitle">Night Keys</h2>
      <p>Shape a Reed chord. Hear how Alpha answers the same six notes.</p>
    </div>
    ${card ? "" : '<a id="cardDownload" hidden download href="./R115.zip">Download card studio ↓</a>'}
    </div>
    <div class="cardSurface">
      <div class="cardLine">
        <div class="tag">DESTINATION</div>
        <div class="cardTabs" role="group" aria-label="Destination">
          <button data-engine="sample" aria-pressed="true">Browser</button>
          <button data-engine="model" aria-pressed="false">Alpha simulation</button>
          ${card ? '<button data-engine="usb" aria-pressed="false">Alpha USB</button>' : ""}
        </div>
      </div>
      <div class="cardScope">
        <div id="cardChart">
          <canvas width="1800" height="216" id="cardWave" aria-label="Rendered waveform"></canvas>
          <div class="cardNotes"><span>D4 F4 A4</span><span>A4</span><span>F4</span><span>C5</span></div>
          <span id="cardCursor" hidden></span>
        </div>
        <div id="cardMidi" hidden>
          <p>Use Alpha’s factory Reed route on native Keys, cable 2. Check the port on your computer first. Play sends CC73 and CC72 before the notes. Volume and Panic stay on the instrument.</p>
          <div class="cardLine"><button id="cardPorts">Find MIDI outputs</button>
            <select id="cardPort" aria-label="Alpha Keys output" hidden></select>
          </div>
        </div>
      </div>
      <div class="cardLine cardTransport">
        <div class="cardActions">
          <button id="cardPlay">▶ Play chord</button>
          <button id="cardStop">■ Stop</button>
        </div>
        <p id="cardSource"></p>
      </div>
      <div class="cardControls">
      ${["Attack", "Release"]
        .map(
          (
            id,
            i,
          ) => `<label for="card${id}">${id}<output id="card${id}Value" for="card${id}"></output>
        <input id="card${id}" type="range" min="0" max="127" value="${i ? factory.release : factory.attack}">
        </label>`,
        )
        .join("")}
      </div>
      <div class="cardLine">
        <p id="cardStatus" role="status">Enable sound, then play. Each take lasts two seconds.</p>
        <div class="cardActions cardFiles">
          <button id="cardReset">Reset</button><button id="cardSave">Save patch</button><button id="cardOpen">Open patch</button>
          <input type="file" id="cardFile" accept=".json" hidden>
        </div>
      </div>
    </div>
    <div class="cardLinks">
      <a href="${local}#r90"><strong>mMedia ↗</strong><span>Edit the portable Reed, play it and export the changes.</span></a>
      <a href="${local}#r98"><strong>Concert bank ↗</strong><span>Strike eight drums. Compare the long and short hits.</span></a>
      ${card ? '<a href="ALPHA.HTM"><strong>Alpha rehearsal ↗</strong><span>Follow eight bars. Compare flash attacks with synth alone.</span></a>' : ""}
      ${card ? '<a href="APC.HTM#pads"><strong>APC Live ↗</strong><span>Play the kit pads in the original browser simulator.</span></a>' : '<a href="#library"><strong>Sample library ↗</strong><span>Try three instruments or open your own folder.</span></a>'}
    </div>
    <details id="cardGuide"><summary>${card ? "Playing Alpha and opening the studio locally" : "What travels with the studio"}</summary>
    <p>Browser plays the original 24 kHz samples from NIGHT 8. Its envelope ends with the sample. Alpha simulation runs APC Live R101 in WebAssembly with the shorter flash attack, a sustained synth voice and effects. Both play here at 48 kHz.</p>
    <p>The same attack and release values map to different engines. Alpha takes MIDI controls 73 and 72 on the current Keys route. The separate APC Live simulator has its own sound and song.</p>
    ${
      card
        ? `<p>Alpha USB is opt-in. You need an available Web MIDI output. No browser audio plays on this route. Stop only releases this page’s keys. The browser cannot confirm the board’s sound. Avoid playing the same notes from another controller.</p>
      <p>If access is blocked, save your patch and copy this trusted studio to the computer. Open <strong>START.HTM</strong> on loopback using the instructions in <a href="LOCAL.TXT">LOCAL.TXT</a>. Import the JSON patch and select the output again. Keep the card root private.</p>`
        : `<p>Unzip the card studio on your computer. Open START.HTM for Night Keys, the illustrated mMedia editor, APC Live and the eight-bar Alpha rehearsal. Use the offline studio for an explicit Alpha USB destination. No device connection is made here.</p>`
    }
    </details>`;
  // Only a published lab build offers the optional large card archive.
  // Never query a sibling file, a remote site or the public gallery.
  if (
    !card &&
    /^https?:$/.test(location.protocol) &&
    document.querySelector("a.brand")?.getAttribute("href") === "/minimidi"
  ) {
    fetch("./R115.zip", { method: "HEAD", redirect: "error" })
      .then((response) => {
        if (
          response.ok &&
          response.headers.get("content-type")?.includes("zip")
        )
          find("Download").hidden = false;
      })
      .catch(() => {});
  }
  const reed = readBank(
    Uint8Array.from(atob(sdURL.split(",")[1]), (c) => c.charCodeAt(0)),
  ).get(8);
  const attack = find("Attack"),
    release = find("Release"),
    play = find("Play");
  const cursor = find("Cursor"),
    status = find("Status");
  const report = (t) => {
    status.textContent = t;
  };
  const controls = () => ({ attack: +attack.value, release: +release.value });
  let engine = "sample",
    take,
    epoch = 0,
    raf,
    node,
    timeout,
    frame;
  function stop() {
    ++epoch;
    cancelAnimationFrame(raf);
    clearTimeout(timeout);
    if (node) {
      node.onended = null;
      node.stop();
      node.disconnect();
      node = undefined;
    }
    usb?.silence();
    cursor.hidden = true;
    play.disabled = false;
    report("Stopped");
  }
  const usb = card ? keysOutput(panel, stop, report) : null;
  function redraw() {
    cancelAnimationFrame(frame);
    const state = controls();
    const { rise, fall } = shape(state);
    const display = (v, ms) =>
      engine === "sample" ? ms + " ms · " + v : "CC value " + v;
    find("AttackValue").textContent = display(state.attack, rise);
    find("ReleaseValue").textContent = display(state.release, fall);
    find("Source").textContent = {
      sample: "Reed · SD sample · 120 BPM",
      model: "Simulated R101 · flash + synth · 48 frames/block",
      usb: "MIDI out only · no audio return",
    }[engine];
    find("Midi").hidden = engine !== "usb";
    find("Chart").hidden = engine === "usb";
    take = null;
    if (engine === "usb") return;
    try {
      take = engine === "sample" ? sampled(reed, state) : simulated(state);
      const canvas = find("Wave"),
        c = canvas.getContext("2d");
      const w = canvas.width,
        h = canvas.height;
      c.clearRect(0, 0, w, h);
      c.fillStyle = engine === "sample" ? "#87e0bc" : "#ffd078";
      for (let x = 0; x < w; x++) {
        let lo = 0,
          hi = 0;
        for (
          let i = Math.floor((x * take[0].length) / w);
          i < ((x + 1) * take[0].length) / w;
          i++
        ) {
          const v = take[0][i];
          lo = Math.min(lo, v);
          hi = Math.max(hi, v);
        }
        c.fillRect(x, h / 2 - hi / 110, 1, 1 + (hi - lo) / 110);
      }
    } catch (e) {
      report(e.message);
    }
  }
  function apply(state) {
    stop();
    attack.value = state.attack;
    release.value = state.release;
    redraw();
  }
  function select(button) {
    stop();
    usb?.disconnect();
    for (const option of panel.querySelectorAll("[data-engine]"))
      option.setAttribute("aria-pressed", String(option === button));
    engine = button.dataset.engine;
    report(
      engine === "usb"
        ? "Choose Alpha Keys first."
        : "Ready · " + (engine === "model" ? "Alpha simulation" : "Browser"),
    );
    redraw();
  }
  for (const button of panel.querySelectorAll("[data-engine]"))
    button.onclick = () => select(button);
  for (const slider of [attack, release])
    slider.oninput = () => {
      stop();
      report("Envelope changed. Play to compare.");
      take = null;
      cancelAnimationFrame(frame);
      frame = requestAnimationFrame(redraw);
    };
  find("Reset").onclick = () => apply(factory);
  find("Stop").onclick = stop;
  play.onclick = async () => {
    if (!soundEnabled()) {
      report("Enable sound in the header, then play.");
      return;
    }
    stop();
    const token = epoch;
    play.disabled = true;
    try {
      if (engine === "usb") {
        usb.play(events(controls()));
        if (token !== epoch) return;
        report("Sending MIDI · board playback unverified");
        timeout = setTimeout(stop, duration);
        return;
      }
      if (!take) redraw();
      if (!take) throw Error("Render unavailable.");
      const ctx = audio();
      await ctx.resume();
      if (token !== epoch) return;
      const pcm = ctx.createBuffer(take.length, take[0].length, 48000);
      for (const [ch, samples] of take.entries()) {
        const data = pcm.getChannelData(ch);
        for (let i = 0; i < samples.length; i++) data[i] = samples[i] / 65536;
      }
      node = ctx.createBufferSource();
      node.buffer = pcm;
      node.connect(output());
      node.onended = () => {
        if (token === epoch) stop();
      };
      report(
        engine === "sample"
          ? "Playing sampled Reed"
          : "Playing Alpha simulation",
      );
      const start = ctx.currentTime;
      node.start(start);
      cursor.hidden = false;
      function follow() {
        cursor.style.left =
          Math.min(100, ((ctx.currentTime - start) * 100000) / duration) + "%";
        raf = requestAnimationFrame(follow);
      }
      follow();
    } catch (e) {
      if (token === epoch) {
        stop();
        report(e.message);
      }
    }
  };
  find("Save").onclick = () => {
    const blob = new Blob(
      [JSON.stringify({ format: "NIGHT8-REED-1", ...controls() }) + "\n"],
      { type: "application/json" },
    );
    const link = document.createElement("a");
    link.href = URL.createObjectURL(blob);
    link.download = "Reed.json";
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 10000);
  };
  const file = find("File");
  find("Open").onclick = () => file.click();
  file.onchange = async () => {
    const [selected] = file.files;
    file.value = "";
    if (!selected) return;
    const token = epoch;
    try {
      if (selected.size > 256) throw Error();
      const state = readPatch(await selected.text());
      if (token === epoch) {
        apply(state);
        report("Patch loaded. Play to audition.");
      }
    } catch {
      report("Patch rejected. Controls unchanged.");
    }
  };
  const close = () => {
    stop();
    usb?.disconnect();
  };
  onSilence(stop);
  window.addEventListener("pagehide", close);
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) stop();
  });
  redraw();
  if (soundEnabled()) report("Ready · Browser");
  return () => {
    close();
    if (engine === "usb") select(panel.querySelector('[data-engine="sample"]'));
  };
}
