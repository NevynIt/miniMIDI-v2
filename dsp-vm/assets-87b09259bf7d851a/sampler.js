import { prepare, read } from "./indexer.js";
import { soundfont, wave } from "./samples.js";

// The demos are original PCM source files. All pitch changes, envelopes,
// voice allocation, looping, velocity selection and effects run in the Pico engine.
function instruments() {
  const files = new Map();
  function add(name, data) {
    files.set(name, new File([data], name));
  }
  function tone(partials) {
    const pcm = new Uint8Array(22050 * 3 * 2);
    const v = new DataView(pcm.buffer);
    for (let i = 0; i < pcm.length / 2; i++) {
      const t = i / 22050;
      let y = 0;
      for (const [ratio, gain, decay] of partials)
        y += gain * Math.sin(2 * Math.PI * 261.626 * ratio * t) * Math.exp(-decay * t);
      const fade = Math.min(1, t / 0.004, (3 - t) / 0.12);
      v.setInt16(i * 2, Math.round(9200 * y * fade), true);
    }
    return pcm;
  }
  add(
    "Cloud Keys.sf2",
    soundfont(
      tone([
        [1, 0.63, 1.3],
        [1.003, 0.22, 1.4],
        [3, 0.22, 3.8],
        [5, 0.08, 7],
      ]),
      "Cloud Keys",
    ),
  );
  add(
    "Soft.wav",
    wave(
      tone([
        [1, 0.65, 1.5],
        [2.01, 0.12, 3],
        [2.99, 0.09, 4],
      ]),
    ),
  );
  add(
    "Bright.wav",
    wave(
      tone([
        [1, 0.54, 1.4],
        [2.01, 0.21, 3],
        [4.02, 0.16, 4],
        [6.4, 0.15, 4],
        [9.1, 0.07, 6],
      ]),
    ),
  );
  add(
    "Glass Bells.dspreset",
    '<DecentSampler><groups><group rootNote="60" loNote="24" hiNote="108" ampEnvRelease="0.62">' +
      '<sample path="Soft.wav" hiVel="79"/><sample path="Bright.wav" loVel="80"/></group></groups></DecentSampler>',
  );
  return files;
}

const $ = (id) => document.getElementById(id);
const pressed = (id) => $(id).getAttribute("aria-pressed") === "true";
function toggle(id, on) {
  $(id).setAttribute("aria-pressed", String(on));
}
function nameOf(n) {
  return (
    ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"][n % 12] + (Math.floor(n / 12) - 1)
  );
}
const piano = $("piano"),
  canvas = document.querySelector("canvas");
const held = new Map(),
  nodes = new Set(),
  timers = [];
const symbols = "awsedftgyhujkolp;".split("");
const small = matchMedia("(max-width:620px)");
let vm,
  bank,
  personal,
  audio,
  demos,
  octave = 60,
  revision = 0,
  session = 0;
let envelopes = [];
let readBytes = 0,
  next = 0,
  busy = false,
  space = false;
function fail(e) {
  stop();
  if (!bank) $("layer").textContent = "Choose an instrument";
  $("status").textContent = e.message;
}
// Overview of the original demo sample while idle. The live scope below
// uses the stereo player's left output, including any VM effect.
async function overview(pack) {
  return Promise.all(
    pack.presets[0].zones.map(async (z) => {
      const raw = await read(pack.sources[z.file].file, z.offset, z.frames * 2);
      const samples = new DataView(raw.buffer, raw.byteOffset, raw.byteLength);
      const peaks = new Float32Array(240);
      for (let i = 0; i < z.frames; i++) {
        const col = Math.floor((i * peaks.length) / z.frames);
        peaks[col] = Math.max(peaks[col], Math.abs(samples.getInt16(i * 2, true)) / 32768);
      }
      return peaks;
    }),
  );
}
function draw(samples) {
  const ctx = canvas.getContext("2d"),
    { width, height } = canvas;
  ctx.clearRect(0, 0, width, height);
  ctx.strokeStyle = "#233137";
  ctx.beginPath();
  for (let x = 0; x < width; x += width / 24) {
    ctx.moveTo(x, 0);
    ctx.lineTo(x, height);
  }
  ctx.moveTo(0, height / 2);
  ctx.lineTo(width, height / 2);
  ctx.stroke();
  ctx.strokeStyle = getComputedStyle(document.body).getPropertyValue("--accent");
  if (!samples) {
    ctx.globalAlpha = 0.72;
    ctx.lineWidth = 3;
    ctx.beginPath();
    const peaks = envelopes[+($("velocity").value >= 80)] || envelopes[0];
    peaks?.forEach((peak, i) => {
      const x = ((i + 0.5) * width) / peaks.length,
        y = height * 0.65,
        h = height * peak;
      ctx.moveTo(x, y - h);
      ctx.lineTo(x, y + h);
    });
    ctx.stroke();
    ctx.globalAlpha = 1;
    return;
  }
  ctx.lineWidth = 2.4;
  ctx.beginPath();
  for (let i = 0; i < samples.length; i++)
    ctx.lineTo((width * i) / (samples.length - 1), height * (0.5 - 0.44 * Math.tanh(samples[i] * 5)));
  ctx.stroke();
}
function stats() {
  const n = vm?.active() || 0;
  $("voices").textContent = n + (n === 1 ? " voice" : " voices");
  $("reads").textContent = (readBytes / 1024).toFixed(1) + " KiB read";
}

// The browser schedules only a few milliseconds ahead. Fill the same bounded
// page requests that stream.hpp would resolve against the card on a Pico.
async function pump(token) {
  if (token !== session) return;
  busy = true;
  try {
    while (vm.active() && next < audio.currentTime + 0.033) {
      const buffer = audio.createBuffer(2, 512, 48000);
      for (let j = 0; j < 8; j++) {
        for (let page = 0, ptr; page < 64 && (ptr = vm.need()); page++) {
          const [id, pos, len] = new Uint32Array(vm.memory.buffer, ptr, 3);
          const data = await read(bank.sources[id].file, pos, len);
          if (token !== session) return;
          new Uint8Array(vm.memory.buffer, vm.scratch(), len).set(data);
          if (!vm.supply(len)) throw Error("The instrument rejected a sample page.");
          readBytes += len;
        }
        const left = vm.render(pressed("ember"));
        for (const [channel, ptr] of [
          [0, left],
          [1, vm.right()],
        ]) {
          const pcm = new Int16Array(vm.memory.buffer, ptr, 64);
          const dest = buffer.getChannelData(channel);
          for (let k = 0; k < 64; k++) dest[j * 64 + k] = pcm[k] / 32768;
        }
      }
      const node = audio.createBufferSource();
      node.buffer = buffer;
      node.connect(labSound.output(audio));
      nodes.add(node);
      node.onended = () => nodes.delete(node);
      next = Math.max(next, audio.currentTime + 0.003);
      node.start(next);
      next += buffer.duration;
      draw(buffer.getChannelData(0));
      stats();
    }
    if (vm.active()) setTimeout(() => pump(token), 6);
    else {
      busy = false;
      draw();
    }
  } catch (e) {
    if (token === session) fail(e);
  }
}
function wake() {
  audio ??= new AudioContext({ latencyHint: "interactive" });
  if (audio.state === "suspended" || audio.state === "interrupted") audio.resume().catch(fail);
}
function send(status, n, v) {
  if (!bank) return;
  vm.send(status, n, v);
  if (!busy && vm.active()) pump(session);
}
function mark() {
  const notes = new Set(held.values());
  for (const key of piano.children) key.classList.toggle("playing", notes.has(+key.dataset.key));
}
function release(id) {
  const key = held.get(id);
  if (key === undefined) return;
  held.delete(id);
  if (![...held.values()].includes(key)) send(128, key, 0);
  mark();
}
function press(id, key, vel = +$("velocity").value) {
  if (!bank || held.get(id) === key) return;
  wake();
  release(id);
  const old = new Uint32Array(vm.memory.buffer, vm.counts(), 9)[1];
  held.set(id, key);
  send(144, key, vel);
  const zone = bank.presets[+$("program").value].zones[vm.region() - bank.first];
  $("note").textContent = nameOf(key) + " · " + vel;
  $("layer").textContent =
    !zone || new Uint32Array(vm.memory.buffer, vm.counts(), 9)[1] === old
      ? "Outside this preset"
      : bank.sources[zone.file].file.name;
  mark();
}
function stop() {
  ++session;
  while (timers.length) clearTimeout(timers.pop());
  held.clear();
  space = busy = false;
  next = 0;
  toggle("phrase", false);
  toggle("pedal", false);
  vm?.send(176, 120, 0);
  for (const node of nodes) node.stop();
  nodes.clear();
  mark();
  stats();
  draw();
}
function pedal() {
  send(176, 64, space || pressed("pedal") ? 127 : 0);
}
$("pedal").onclick = () => {
  toggle("pedal", !pressed("pedal"));
  pedal();
};
$("ember").onclick = () => toggle("ember", !pressed("ember"));
$("stop").onclick = stop;
$("velocity").oninput = () => {
  $("value").value = $("velocity").value;
  if (!busy) draw();
};
$("phrase").onclick = () => {
  const playing = pressed("phrase");
  stop();
  if (!bank || playing) return;
  wake();
  toggle("phrase", true);
  // Two identical figures at different velocities expose the two bell regions.
  [0, 4, 7, 11, 7, 4, 0, 4, 7, 11, 7, 4].forEach((delta, i) => {
    const id = "phrase" + i;
    timers.push(
      setTimeout(() => press(id, octave + delta, i < 6 ? 65 : 112), i * 210),
      setTimeout(() => release(id), i * 210 + 505),
    );
  });
  timers.push(setTimeout(() => toggle("phrase", false), 2850));
};

function keyboard(delta = 0) {
  stop();
  octave += delta;
  $("down").disabled = octave <= 24;
  $("up").disabled = octave >= 84;
  const count = small.matches ? 13 : 25;
  $("range").textContent = nameOf(octave) + " – " + nameOf(octave + count - 1);
  piano.replaceChildren();
  let white = 0;
  for (let i = 0; i < count; i++) {
    const button = document.createElement("button"),
      key = octave + i;
    button.dataset.key = key;
    button.setAttribute("aria-label", nameOf(key));
    button.textContent = symbols[i]?.toUpperCase() || (i % 12 === 0 ? nameOf(key) : "");
    if (nameOf(key).includes("♯")) {
      button.className = "black";
      button.style.left = (white * 100) / (count === 13 ? 8 : 15) + "%";
    } else white++;
    button.onclick = (e) => {
      if (e.detail === 0) {
        const id = Symbol();
        press(id, key);
        timers.push(setTimeout(() => release(id), 350));
      }
    };
    piano.append(button);
  }
}
$("down").onclick = () => keyboard(-12);
$("up").onclick = () => keyboard(12);
small.onchange = () => keyboard();
piano.onpointerdown = (e) => {
  if (e.button || !e.target.dataset.key) return;
  piano.setPointerCapture(e.pointerId);
  press(e.pointerId, +e.target.dataset.key);
};
piano.onpointermove = (e) => {
  if (!piano.hasPointerCapture(e.pointerId)) return;
  const el = document.elementFromPoint(e.clientX, e.clientY);
  if (el?.dataset.key) press(e.pointerId, +el.dataset.key);
  else release(e.pointerId);
};
piano.onlostpointercapture = piano.onpointerup = piano.onpointercancel = (e) => release(e.pointerId);
window.addEventListener("keydown", (e) => {
  if (e.ctrlKey || e.metaKey || e.altKey || e.target.matches("select")) return;
  if (e.key === "Escape") return stop();
  if (e.code === "Space" && !e.target.matches("button:focus-visible,summary")) {
    e.preventDefault();
    space = true;
    return pedal();
  }
  const i = symbols.indexOf(e.key.toLowerCase());
  if (i >= 0 && i < piano.children.length && !e.repeat) press(e.code, octave + i);
});
window.addEventListener("keyup", (e) => {
  if (e.code === "Space") {
    space = false;
    pedal();
  }
  release(e.code);
});
window.addEventListener("blur", stop);
document.addEventListener("visibilitychange", () => {
  if (document.hidden) stop();
});

function program() {
  stop();
  const i = +$("program").value;
  if (!vm.selectProgram(i)) throw Error("Invalid program");
  bank.first = bank.presets.slice(0, i).reduce((n, p) => n + p.zones.length, 0);
  const preset = bank.presets[i];
  $("note").textContent = preset.title;
  $("layer").textContent = preset.zones.length === 1 ? "1 region" : preset.zones.length + " regions";
  $("status").textContent = [
    bank.bytes.length + " B index",
    bank.sources.length + (bank.sources.length === 1 ? " source file" : " source files"),
    "8 voices",
    ...bank.warnings,
  ].join(" · ");
}
async function load(files, path, patch) {
  const token = ++revision;
  if (document.activeElement?.matches("#keys,#bells") && !document.activeElement.matches(":focus-visible"))
    document.activeElement.blur();
  envelopes = [];
  stop();
  if (patch !== "local") $("sources").value = "";
  bank = null;
  $("program").hidden = true;
  $("note").textContent = "—";
  $("layer").textContent = "Loading…";
  $("status").textContent = "Indexing " + path + "…";
  for (const id of ["keys", "bells"]) toggle(id, id === patch);
  document.body.dataset.patch = patch;
  try {
    const pack = await prepare(files, path);
    const peaks = files === demos ? await overview(pack) : [];
    if (token !== revision) return;
    if (pack.bytes.length > 1024 * 1024) throw Error("This bank exceeds the 1 MiB index limit.");
    new Uint8Array(vm.memory.buffer, vm.image(), pack.bytes.length).set(pack.bytes);
    if (!vm.load(pack.bytes.length, 0, 8, true)) throw Error("The instrument rejected this index.");
    bank = pack;
    envelopes = peaks;
    readBytes = 0;
    $("program").replaceChildren(...bank.presets.map((p, i) => new Option(p.title, i)));
    $("program").hidden = bank.presets.length < 2;
    $("tip").textContent =
      patch === "bells"
        ? "Try A at velocity 79, then 80. Glass Bells switches from Soft.wav to Bright.wav."
        : "Tap the keys or play A S D F G H J K. Hold Space to sustain.";
    program();
  } catch (e) {
    if (token === revision) fail(e);
  }
}
$("program").onchange = () => {
  $("program").blur();
  program();
};
$("open").onclick = () => $("sf").click();
$("folder").onclick = () => $("tree").click();
$("sources").onchange = () => {
  $("sources").blur();
  load(personal, $("sources").value, "local");
};
$("tree").onchange = $("sf").onchange = (e) => {
  personal = new Map([...e.target.files].map((f) => [f.webkitRelativePath || f.name, f]));
  e.target.value = "";
  const paths = [...personal.keys()].filter((p) => /\.(sf2|dspreset)$/i.test(p));
  $("sources").replaceChildren(new Option("Your instruments…", ""), ...paths.map((p) => new Option(p, p)));
  $("sources").options[0].disabled = true;
  if (paths.length) $("sources").selectedIndex = 1;
  $("sources").hidden = !paths.length;
  if (paths.length) $("sources").onchange();
  else fail(Error("Choose a PCM16 SF2 or a folder with a .dspreset and WAVs."));
};
keyboard();
(async () => {
  const response = await fetch(new URL("player.wasm", import.meta.url));
  if (!response.ok) throw Error("Sampler could not be loaded.");
  vm = (await WebAssembly.instantiate(await response.arrayBuffer())).instance.exports;
  vm._initialize?.();
  demos = instruments();
  for (const id of ["open", "folder", "bells", "keys"]) $(id).disabled = false;
  $("keys").onclick = () => load(demos, "Cloud Keys.sf2", "keys");
  $("bells").onclick = () => load(demos, "Glass Bells.dspreset", "bells");
  await $("keys").onclick();
})().catch(fail);
