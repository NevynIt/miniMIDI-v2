// Mounted in console.js, sharing the command queue and tagged replies.
const sources = {},
  drafts = new Map();
function register(name, save, load) {
  drafts.set(name, { save, load });
}
function script(source) {
  if (!/^[\t\n\r -~]{1,1536}$/.test(source)) throw Error("Use 1–1536 ASCII bytes");
  return upload(5, new TextEncoder().encode(source), source);
}
const setups = COVER_SCRIPTS;
const sets = [
  ["First Light", "Sweep + two sends", "#c9fa79", "BAND"],
  ["Glass Tide", "Six-voice chords", "#a9d8fa", "DSP"],
  ["Night Train", "16-bar journey", "#ffc19c", "SEQ"],
  ["Night Ferry", "Routes in motion", "#c8c0fb", "PATCH"],
  ["Tide", "Lua writes the tune", "#9ee2ce", "LUA"],
  ["Afterglow", "All four engines", "#ffadc4", "STUDIO"],
];
const art = (index) => {
  const strokes = [];
  function line(d, width = 1.6) {
    strokes.push('<path d="' + d + '" stroke-width="' + width + '"/>');
  }
  for (let n = 0; n < 12; n++) {
    const t = n / 11;
    if (index === 0)
      line(
        "M0 " + (71 - t * 28) + " Q44 " + (80 - t * 36) + " 85 " + (55 - t * 48) + " T180 " + (52 - t * 14),
      );
    if (index === 1)
      strokes.push(
        '<ellipse cx="' +
          (38 + n * 9.5) +
          '" cy="40" rx="28" ry="33" transform="rotate(' +
          (n * 10 - 56) +
          " " +
          (38 + n * 9.5) +
          ' 40)"/>',
      );
    if (index === 2) line("M" + (-80 + n * 23) + " 86 L" + (58 + n * 6) + " 28 L" + (58 + n * 6) + " 3");
    if (index === 3)
      line(
        "M0 " +
          (16 + n * 4.2) +
          " H" +
          (20 + n * 4.1) +
          " Q" +
          (37 + n * 3.4) +
          " " +
          (16 + n * 4.2) +
          " " +
          (57 + n * 4) +
          " 40 T" +
          (105 + n * 3.8) +
          " " +
          (67 - n * 5) +
          " H180",
      );
    if (index === 5)
      strokes.push(
        '<ellipse cx="90" cy="40" rx="' +
          (79 - 4 * n) +
          '" ry="' +
          (35 - 2.5 * n) +
          '" transform="rotate(' +
          (n * 7 - 42) +
          ' 90 40)"/>',
      );
    if (index === 4)
      line(
        "M0 " +
          (10 + n * 4.5) +
          " Q25 " +
          (64 - t * 50) +
          " 49 " +
          (47 + t * 22) +
          " T92 " +
          (41 - t * 24) +
          " T138 " +
          (35 + t * 32) +
          " T182 " +
          (28 + t * 8),
      );
  }
  if (index === 0) strokes.push('<circle cx="132" cy="24" r="13" fill="currentColor"/>');
  if (index === 2) strokes.push('<circle cx="28" cy="16" r="11" fill="currentColor"/>');
  return (
    '<svg viewBox="0 0 180 80" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="1.6">' +
    strokes.join("") +
    "</svg>"
  );
};
$("covers").innerHTML = sets
  .map(
    ([title, sub, paper, type], i) =>
      '<button class="set" id="set' +
      i +
      '" style="--paper:' +
      paper +
      '" disabled><span class="track">0' +
      (i + 1) +
      " / " +
      type +
      "<span>▶</span></span>" +
      art(i) +
      '<span class="title">' +
      title +
      '</span><span class="subtitle">' +
      sub +
      "</span></button>",
  )
  .join("");
const act = (line) => send(line).catch((e) => report(e.message));
const launchSet = async (i) => {
  releaseKeys();
  await send("show " + i);
  await send("clear");
  if (i === 5) {
    show(await send("status"));
    const editors = AFTERGLOW_DRAFTS;
    for (const [name, api] of drafts) if (editors[name]) api.load(editors[name]);
  }
};
sets.forEach((v, i) => ($("set" + i).onclick = guard(() => launchSet(i))));
$("runSet").onclick = () => act(current?.show[4] ? "halt" : "start");
$("takeLead").onclick = () => act(current?.script ? "unscript" : current?.show[1] ? "lead" : "follow");
$("steps").innerHTML = "<i></i>".repeat(16);
const names = ["USB L", "USB R", "Synth A", "Synth B", "Kit", "FX X", "FX Y", "Master"];
const vu = (i) => '<span class="vu"><i id="vu' + i + '"></i></span>';
// Same bit order as the audio matrix in Patchbay. Returns only feed later buses.
const destinations = ["left", "right", "x", "y"];
$("strips").innerHTML = names
  .map((name, i) => {
    const link = (id, label, dest) => {
      const title = name + " → " + dest;
      return `<button id="${id}${i}" aria-label="${title}" title="${title}">${label}</button>`;
    };
    return (
      '<div class="channel ' +
      (i === 7 ? "master" : i >= 5 ? "wet" : i >= 2 ? "synth" : "") +
      '"><div class="label">' +
      name +
      ' <output id="vol' +
      i +
      '">–</output></div><div class="meterBox">' +
      vu(i) +
      '<input type="range" min="0" max="127" value="100" aria-label="' +
      name +
      ' level" id="level' +
      i +
      '">' +
      (i === 7 ? vu(8) : "") +
      "</div>" +
      (i < 7
        ? '<div class="pan">' +
          link("left", "L", "Master left") +
          '<input type="range" min="0" max="127" value="64" aria-label="' +
          name +
          ' pan" id="pan' +
          i +
          '">' +
          link("right", "R", "Master right") +
          '</div><div class="patches">' +
          (i < 5 ? link("x", "X", "FX X") : "") +
          (i < 6 ? link("y", "Y", "FX Y") : "") +
          '<button class="mute" id="mute' +
          i +
          '">Mute</button></div>'
        : '<small class="sides">L <span>R</span></small><small id="headroom">–</small>') +
      "</div>"
    );
  })
  .join("");
const modes = ["Off", "Echo", "Reverb", "Drive", "VM · custom", "Low pass"];
$("returns").innerHTML = ["X", "Y"]
  .map(
    (bus, i) =>
      '<div class="bus"><b>FX ' +
      bus +
      '</b><select aria-label="FX ' +
      bus +
      ' mode" id="mode' +
      i +
      '">' +
      modes
        .map((name, m) => (m === 4 && i ? "" : '<option value="' + m + '">' + name + "</option>"))
        .join("") +
      '</select><input id="wet' +
      i +
      '" type="range" aria-label="FX ' +
      bus +
      ' amount" min="0" max="127" value="50"><output id="amount' +
      i +
      '">–</output></div>',
  )
  .join("");
// Coalesce continuous faders. A slow port must not build a backlog of old positions.
const editing = new Map();
function write(id, make) {
  if (!current) return;
  const prior = editing.get(id);
  if (prior) {
    prior.next = make;
    return;
  }
  const job = { next: make };
  editing.set(id, job);
  (async () => {
    try {
      while (job.next) {
        const fn = job.next;
        job.next = null;
        if (current?.show[0] === 3 && current.show[1]) await send("lead");
        await send(fn());
      }
    } catch (e) {
      report(e.message);
    } finally {
      editing.delete(id);
    }
  })();
}
const pressed = (b) => b.getAttribute("aria-pressed") === "true";
const press = (b, v) => b.setAttribute("aria-pressed", !!v);
for (let i = 0; i < 8; i++) {
  const level = $("level" + i),
    pan = $("pan" + i),
    mute = $("mute" + i);
  const change = () => {
    $("vol" + i).textContent = level.value;
    write("strip" + i, () =>
      i === 7 ? "master " + level.value : ["strip", i, level.value, pan.value, +pressed(mute)].join(" "),
    );
  };
  level.oninput = change;
  if (i === 7) continue;
  pan.oninput = change;
  mute.onclick = () => {
    press(mute, !pressed(mute));
    change();
  };
  const links = destinations.map((id) => $(id + i));
  for (const button of links) {
    if (!button) continue;
    button.onclick = () => {
      press(button, !pressed(button));
      write("audio" + i, () => {
        const mask = links.reduce((m, b, bit) => (b && pressed(b) ? m | (1 << bit) : m), 0);
        return "audio " + i + " " + mask;
      });
    };
  }
}
const instruments = [2, 3, 4];
$("stereoMix").onclick = guard(() =>
  enqueue(async (c) => {
    // Hold Night Ferry, then read the live sends. Keep the edits together
    // so a queued set change cannot receive the previous set's routing.
    if (current.show[0] === 3 && current.show[1]) await request(c, "lead");
    const { audio } = await request(c, "status");
    for (const i of instruments) {
      if ((audio[i] & 3) !== 3) await request(c, "audio " + i + " " + (audio[i] | 3));
    }
    show(await request(c, "status"));
  }),
);
for (let i = 0; i < 2; i++) {
  const mode = $("mode" + i),
    level = $("wet" + i);
  mode.onchange = level.oninput = () => {
    $("amount" + i).textContent = level.value;
    write("bus" + i, () => ["bus", i, mode.value, level.value].join(" "));
  };
}
let octave = 3;
const held = new Map(),
  layout = "awsedftgyhujkolp";
const noteName = (key) =>
  ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"][key % 12] + (Math.floor(key / 12) - 1);
function paintKeys() {
  let whites = 0;
  $("piano").replaceChildren();
  for (let i = 0; i <= 24; i++) {
    const key = document.createElement("button"),
      black = [1, 3, 6, 8, 10].includes(i % 12);
    key.disabled = !current;
    key.className = black ? "black" : "white";
    key.id = "note" + i;
    key.style.left = (100 * (whites - (black ? 0.31 : 0))) / 15 + "%";
    key.style.width = (black ? 62 : 100) / 15 + "%";
    key.setAttribute("aria-label", noteName((octave + 1) * 12 + i));
    key.textContent = layout[i]?.toUpperCase() || "";
    key.onpointerdown = (e) => {
      e.preventDefault();
      key.setPointerCapture(e.pointerId);
      playKey(i, true);
    };
    key.onpointerup = key.onlostpointercapture = key.onpointercancel = () => playKey(i, false);
    $("piano").append(key);
    if (!black) whites++;
  }
  $("octave").textContent = "C" + octave;
}
function playKey(i, down) {
  if (!current || i < 0 || held.has(i) === down) return;
  const data = down ? [$("cable").value, (octave + 1) * 12 + i] : held.get(i);
  if (down) held.set(i, data);
  else held.delete(i);
  $("note" + i).classList.toggle("held", down);
  act("key " + data.join(" ") + " " + (down ? 99 : 0));
}
function releaseKeys() {
  for (const i of held.keys()) playKey(i, false);
  held.clear();
  releaseMidi();
}
$("up").onclick = $("down").onclick = (e) => {
  releaseKeys();
  octave = Math.max(0, Math.min(7, octave + (e.target.id === "up" ? 1 : -1)));
  paintKeys();
};
for (const event of ["keydown", "keyup"])
  window.addEventListener(event, (e) => {
    if (active !== "home" || e.repeat || e.ctrlKey || e.altKey || e.metaKey || e.key.length !== 1) return;
    if (event === "keydown" && e.target.matches("input,textarea,select,[contenteditable=true]")) return;
    playKey(layout.indexOf(e.key.toLowerCase()), event === "keydown");
  });
paintKeys();
window.addEventListener("blur", () => {
  for (const i of held.keys()) playKey(i, false);
});
subscribers.page.push(() => {
  for (const i of held.keys()) playKey(i, false);
});
let midi = null;
window.addEventListener("pagehide", releaseMidi);
const activeMidi = new Map();
const midiOut = (port) => midi?.outputs.get($(port === 1 ? "midiA" : "midiB").value);
// Only explicit USB destinations in the simulated Patchbay may play an
// external device. Remember our own notes so stopping never cuts other apps.
const sentNotes = new Map();
function releaseOutputs() {
  for (const { out, ch, key } of sentNotes.values()) {
    try {
      out.send([128 + ch, key, 0]);
    } catch {}
  }
  sentNotes.clear();
}
function outputMidi(cable, status, a, b) {
  if (!cable) return releaseOutputs();
  const out = midiOut(cable);
  if (!out) return;
  const kind = status >> 4,
    ch = status & 15;
  const id = (cable << 12) | (ch << 7) | a;
  try {
    out.send(kind === 12 ? [status, a] : [status, a, b]);
    if (kind === 9 && b) sentNotes.set(id, { out, ch, key: a });
    else if (kind === 8 || kind === 9) sentNotes.delete(id);
  } catch (e) {
    report(e.message);
  }
}
function releaseMidi() {
  for (const { out, port, key, ch } of activeMidi.values()) {
    if (out) {
      try {
        out.send([128 + ch, key, 0]);
      } catch {}
    } else if (current?.sim) session.worker.postMessage({ midi: [port, 128 + ch, key, 0] });
    else if (current) act("key " + port + " " + key + " 0");
  }
  activeMidi.clear();
}
function incoming(e, panel = false) {
  if (!current) return;
  const [status, a, b = 0] = e.data,
    ch = status & 15,
    kind = status >> 4;
  const port = panel ? 1 : +$("cable").value;
  if (panel && kind === 9 && b && a >= 32 && a <= 37) {
    launchSet(a - 32).catch((e) => report(e.message));
    return;
  }
  if (panel && !(kind === 11 && a >= 48 && a <= 55)) return;
  if (![8, 9, 11, 12].includes(kind)) return;
  const out = current.sim ? null : midiOut(port);
  if (kind === 9 && b) activeMidi.set(ch * 128 + a, { out, port, key: a, ch });
  if (kind === 8 || (kind === 9 && !b)) activeMidi.delete(ch * 128 + a);
  if (out) {
    try {
      out.send(panel ? [190, a, b] : e.data);
    } catch (e) {
      report(e.message);
    }
  } else if (current.sim) session.worker.postMessage({ midi: [port, panel ? 190 : status, a, b] });
  else if (panel) act("encoder " + a + " " + b);
  else if (kind === 12) {
    if (a < 4) act("program " + port + " " + a);
  } else if (kind === 11) act("cc " + port + " " + a + " " + b);
  else act("key " + port + " " + a + " " + (kind === 9 ? b : 0));
  $("bridgeState").textContent =
    (out ? out.name : current.sim ? "Simulated Pico" : "Serial") +
    " · " +
    (kind === 11 ? "CC " + a + " · " + b : kind === 12 ? "Program " + a : noteName(a));
}
function bindMidi() {
  releaseKeys();
  if (!midi) return;
  for (const input of midi.inputs.values()) {
    input.onmidimessage = null;
    if (input.id === $("external").value) input.onmidimessage = (e) => incoming(e);
    else if (input.id === $("panel").value) input.onmidimessage = (e) => incoming(e, true);
  }
}
function ports() {
  const list = (id, choices, empty, suggest) => {
    const el = $(id),
      last = el.value;
    el.replaceChildren(new Option(empty, ""), ...choices.map((d) => new Option(d.name, d.id)));
    el.value = choices.find((d) => d.id === last)?.id || suggest?.id || "";
  };
  const isPico = (d) => /minimidi|mM_MIDI|prism|reed|cafe:4052/i.test((d.manufacturer || "") + " " + d.name);
  const sources = Array.from(midi.inputs.values()).filter((d) => !isPico(d) && d.state !== "disconnected");
  const sim = !!session?.sim;
  const outs = Array.from(midi.outputs.values()).filter(
    (d) => isPico(d) !== sim && d.state !== "disconnected",
  );
  list("external", sources, "On-screen keyboard");
  list("panel", sources, "No APC panel");
  if (sim) {
    list("midiA", outs, "No MIDI output");
    list("midiB", outs, "No MIDI output");
  } else {
    list("midiA", outs, "Serial A", outs.find((d) => /prism/i.test(d.name)) || outs[0]);
    list("midiB", outs, "Serial B", outs.find((d) => /reed/i.test(d.name)) || outs[1]);
  }
  bindMidi();
  $("bridgeState").textContent = sources.length
    ? sources.length + " external MIDI inputs · select a keyboard"
    : "No external MIDI inputs found";
}
$("midiSetup").onclick = guard(async () => {
  if (!navigator.requestMIDIAccess) throw Error("Web MIDI needs desktop Chrome or Edge");
  midi = await navigator.requestMIDIAccess({ sysex: false });
  ports();
  midi.onstatechange = (e) => {
    if (e.port.connection !== "open") ports();
  };
});
for (const id of ["external", "panel", "midiA", "midiB", "cable"])
  $(id).onchange = () => {
    releaseOutputs();
    bindMidi();
  };
register(
  "perform",
  () => ({
    octave,
    cable: +$("cable").value,
    midi: ["external", "panel", "midiA", "midiB"].map((id) => $(id).value),
  }),
  (saved) => {
    if (Number.isInteger(saved?.octave) && saved.octave >= 0 && saved.octave <= 7) octave = saved.octave;
    $("cable").value = saved?.cable === 2 ? "2" : "1";
    paintKeys();
    if (midi && Array.isArray(saved?.midi))
      ["external", "panel", "midiA", "midiB"].forEach((id, i) => {
        if (current?.sim && i >= 2) return;
        if ([...$(id).options].some((o) => o.value === saved.midi[i])) $(id).value = saved.midi[i];
      });
    bindMidi();
  },
);
const saveState = (msg) => {
  $("saveState").textContent = msg;
  report(msg);
};
function saveDrafts() {
  return Object.fromEntries([...drafts].map(([key, api]) => [key, api.save()]));
}
$("saveFile").onclick = guard(async () => {
  releaseKeys();
  const editors = saveDrafts();
  const installed = {};
  for (let i = 1; i <= 4; i++)
    if (sources[i] && sources[i].hash === current.images[i - 1]) installed[i] = sources[i];
  const bytes = await enqueue(async (c) => {
    try {
      const { length } = await request(c, "snapshot");
      let text = "";
      for (let pos = 0; pos < length; pos += 384) text += (await request(c, "fetch " + pos)).data;
      if (text.length !== 2 * length) throw Error("Incomplete project");
      return text;
    } finally {
      if (!c.closing) await request(c, "cancel");
    }
  });
  const file = JSON.stringify({ format: "miniMIDI Studio 1", bytes, installed, editors }, null, 2);
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([file], { type: "application/json" }));
  a.download = sets[current.show[0]][0] + ".mms";
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 10000);
  saveState("Saved " + a.download + " · " + bytes.length / 2 + " bytes");
});
$("openFile").onclick = () => $("chooseFile").click();
$("chooseFile").onchange = guard(async () => {
  const file = $("chooseFile").files[0];
  $("chooseFile").value = "";
  if (!file) return;
  if (file.size > 512 * 1024) throw Error("Oversized Studio project");
  const p = JSON.parse(await file.text());
  if (
    p.format !== "miniMIDI Studio 1" ||
    typeof p.bytes !== "string" ||
    p.bytes.length > 36864 ||
    !/^4d4d5331(?:[0-9a-f]{2})+$/.test(p.bytes)
  )
    throw Error("Choose a Studio .mms file");
  if (!confirm("Replace live edits and run this project? A project may include a Lua script.")) return;
  releaseKeys();
  await enqueue(async (c) => {
    try {
      await request(c, "project " + p.bytes.length / 2);
      for (let i = 0; i < p.bytes.length; i += 512)
        await request(c, "part " + i / 2 + " " + p.bytes.slice(i, i + 512));
      await request(c, "recall");
      show(await request(c, "status"));
    } finally {
      if (!c.closing) await request(c, "cancel");
    }
  });
  for (let i = 1; i <= 4; i++) sources[i] = p.installed?.[i];
  for (const [name, api] of drafts) if (p.editors?.[name]) api.load(p.editors[name]);
  saveState("Loaded " + file.name + (current.sim ? " · in simulation" : " · read back from Pico"));
});
for (const [id, verb] of [
  ["storeBoot", "save"],
  ["clearBoot", "clear"],
  ["recallBoot", "load"],
]) {
  $(id).onclick = guard(async () => {
    if (verb !== "load" && current.streams) throw Error("Close active audio streams before writing flash");
    if (
      !confirm(
        verb === "save"
          ? "Stop playback and replace the boot project with the current set?"
          : verb === "clear"
            ? "Stop playback and clear the boot project?"
            : "Replace live edits with the boot project?",
      )
    )
      return;
    releaseKeys();
    await send("boot " + verb);
    show(await send("status"));
    saveState(
      verb === "save"
        ? current.sim
          ? "Stored in this browser · restart the simulation to recall it"
          : "Stored · unplug and reconnect to try it"
        : verb === "clear"
          ? "Boot project cleared"
          : "Boot project loaded",
    );
  });
}
let simulated;
subscribers.status.push((s) => {
  const sim = !!s?.sim;
  if (simulated !== sim) {
    simulated = sim;
    $("deviceNote").hidden = $("deviceFx").hidden = $("deviceMidi").hidden = sim;
    $("simNote").hidden = $("simMidi").hidden = !sim;
    $("stageLabel").textContent = sim ? "01  /  SIMULATED PICO" : "01  /  LIVE SETS";
    $("engineTitle").textContent = sim
      ? "Simulated Pico · 48 kHz · Fixed16"
      : "Two MIDI pairs · stereo both ways · one cable";
    $("storeBoot").textContent = sim ? "Save in browser" : "Save to Pico";
    $("labelA").textContent = sim ? "USB A out" : "Keys A";
    $("labelB").textContent = sim ? "USB B out" : "Keys B";
    $("saveState").textContent = "";
  }
  $("stageIntro").textContent = sim
    ? "Choose a cover or play the keys below"
    : s
      ? "Listen → Press a cover"
      : "Simulate Pico or connect a board over USB";
  for (const el of document.querySelectorAll("#home input,#home select")) el.disabled = !s;
  $("midiSetup").disabled = !s;
  if (!s) {
    releaseKeys();
    paintKeys();
    for (let i = 0; i < 9; i++) $("vu" + i).style.clipPath = "inset(100% 0 0)";
    $("headroom").textContent = "–";
    return;
  }
  const [set, auto, section, step, playing] = s.show;
  sets.forEach((v, i) => press($("set" + i), set === i && playing));
  $("runSet").textContent = playing ? "■ Halt" : "▶ Start";
  const [following, count] = s.automation || [];
  $("takeLead").disabled = !auto && !s.automation;
  $("takeLead").textContent = s.script ? "Stop script" : auto ? "Take over" : "Follow cues";
  $("takeLead").title = auto ? "Keep the notes, pause automation" : "Resume at the next cue";
  const action = following && count && [
    "Feedback " + Math.round(100 * s.echoFeedback / 128) + "%",
    s.seq[10] > 63 ? "Minor" : "Major",
    "Scene " + "ABC"[s.seq[7]],
    ["Departure", "Crossing", "Fog bank", "Round trip"][section],
    "Colour " + (s.knobs[0] & 127),
    "Filter " + s.fxKnobs[0],
  ][set];
  $("songState").textContent = sets[set][0] + " · " +
    (playing ? "Bar " + (1 + (step >> 4)) + (action ? " · " + action : "") : "Stopped");
  $("songState").title = following ? count + " cues played on the sequencer clock" : "Manual control";
  Array.from($("steps").children).forEach((b, i) => b.classList.toggle("on", playing && i === step % 16));
  for (const b of document.querySelectorAll("[data-scene]")) b.disabled = set === 1 || set === 3;
  $("rackState").textContent = s.rack[0] ? "Glass · six voices" : "Dual synth + kit";
  $("voices").textContent =
    "A " +
    s.duet[2] +
    "/" +
    s.rack[1] +
    (s.rack[2] ? "  ·  B " + s.duet[3] + "/" + s.rack[2] : "") +
    " voices";
  const [left, right] = s.peaks.slice(7);
  const sides = (left ? 1 : 0) | (right ? 2 : 0);
  $("headroom").textContent =
    Math.max(left, right) >= 32767 ? "CLIP" : ["–", "L only", "R only", "L + R"][sides];
  $("stereoMix").disabled = instruments.every((i) => (s.audio[i] & 3) === 3);
  for (let i = 0; i < 9; i++) {
    const db = 20 * Math.log10(Math.max(1, s.peaks[i]) / 32768);
    $("vu" + i).style.clipPath = "inset(" + Math.min(100, (-db * 100) / 48) + "% 0 0)";
    if (i >= 8) continue;
    const w = i === 7 ? s.master : s.strips[i];
    if (!editing.has("strip" + i)) {
      $("vol" + i).textContent = $("level" + i).value = w & 127;
      if (i < 7) {
        $("pan" + i).value = (w >> 8) & 127;
        press($("mute" + i), w & 65536);
      }
    }
    if (i < 7 && !editing.has("audio" + i))
      destinations.forEach((id, bit) => {
        const button = $(id + i);
        if (button) press(button, s.audio[i] & (1 << bit));
      });
  }
  $("mode0").options[4].disabled = !s.images[3];
  for (let i = 0; i < 2; i++)
    if (!editing.has("bus" + i)) {
      $("mode" + i).value = s.buses[i * 2];
      $("amount" + i).textContent = $("wet" + i).value = s.buses[i * 2 + 1];
    }
  const route = s.routes[+$("cable").value - 1];
  $("routeState").textContent =
    "Keys " +
    ($("cable").value === "1" ? "A" : "B") +
    " → " +
    (["Synth A", "Synth B", "Kit", "USB A", "USB B", "Record", "MIDI FX", "Arp"]
      .filter((d, i) => route & (1 << i))
      .join(" + ") || "Unpatched");
  $("recallBoot").disabled = $("clearBoot").disabled = !s.boot;
  $("bootInfo").textContent =
    (sim ? "Browser · " : "") +
    (s.boot ? "Boot project saved" : "Boot slot empty") +
    (s.streams ? " · Stop audio streams before writing flash" : "");
  $("timing").textContent +=
    (sim ? " · " : " · " + s.late + " late transfers · ") + Math.round(s.duet[4] / 1024) + " KiB Lua";
});

show(null);
