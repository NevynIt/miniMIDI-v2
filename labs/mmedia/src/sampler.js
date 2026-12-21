import {
  audio as audioContext,
  output,
  dialogHeader,
  soundEnabled,
  onSilence,
} from "./sound.js";
import { prepare, read, reopen, palette, keyRange } from "./indexer.js";
import encoded from "./sampler-wasm.js";

let current,
  collection = [];
export function forgetSet() {
  collection = [];
  current?.close();
}
const size = (n) =>
  n < 1024
    ? n + " B"
    : n < 1048576
      ? (n / 1024).toFixed(1) + " KiB"
      : (n / 1048576).toFixed(1) + " MiB";
const letters = "awsedftgyhujkolp";
const note = (n) =>
  ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"][n % 12] +
  (Math.floor(n / 12) - 1);
function save(bytes, name) {
  const link = document.createElement("a");
  link.href = URL.createObjectURL(
    new Blob([bytes], { type: "application/octet-stream" }),
  );
  link.download = name.replace(/[^\w.-]/g, "_") + ".mmi";
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 2000);
}
export async function engine() {
  const bytes = Uint8Array.from(atob(encoded), (c) => c.charCodeAt(0));
  const { instance } = await WebAssembly.instantiate(bytes);
  const vm = instance.exports;
  vm._initialize?.();
  return vm;
}
export async function fill(
  vm,
  pack,
  readback = () => {},
  limit = 64,
  valid = () => true,
) {
  let addr;
  for (let i = 0; i < limit && (addr = vm.need()); i++) {
    const [file, pos, n] = new Uint32Array(vm.memory.buffer, addr, 3);
    const bytes = await read(pack.sources[file].file, pos, n);
    if (!valid()) return;
    new Uint8Array(vm.memory.buffer, vm.scratch(), n).set(bytes);
    if (!vm.supply(n)) throw Error("Playback page was rejected");
    readback(n);
  }
}
export function attachSampler(card, files, path, patches, title) {
  const button = document.createElement("button");
  button.className = "samplePrepare";
  button.textContent = "Prepare for miniMIDI";
  button.onclick = () => open(files, path, patches, title);
  card.append(button);
}
async function open(files, path, patches, title) {
  current?.close();
  const dlg = document.createElement("dialog");
  current = dlg;
  dlg.className = "sampleLab";
  dlg.innerHTML = `
 <header><button id="sClose" aria-label="Close sampler">✕</button></header>
 <div class="sHeading"><small>SAMPLED INSTRUMENT</small><h2></h2></div>
 <section class="sTools"><label>Preset<select id="sPreset"></select></label><button id="sMake" class="sAccent">Prepare</button>
 <details class="sRange"><summary>Key range</summary><label>First<input id="sLo" type="number" min="0" max="127" value="0"></label>
 <label>Last<input id="sHi" type="number" min="0" max="127" value="127"></label></details>
 <button id="sOpen">Open index</button><input id="sFile" type="file" accept=".mmi" hidden></section>
 <div class="sStatus" role="status">Prepare checks the original files locally. Larger banks take longer. Only the index is saved.</div>
 <div id="sReady" hidden>
 <section class="sScope">
 <div class="sMetrics"><b id="sMap"></b><span id="sReading"></span></div>
 <canvas width="1024" height="148" aria-label="Key and velocity regions. Lit regions follow the last played note."></canvas>
 <div class="sPiano"><button aria-label="Down an octave" id="sDown">−</button><div id="sNotes"></div><button aria-label="Up an octave" id="sUp">+</button></div>
 </section>
 <section class="sTools"><button id="sPlay">▶ Phrase</button><button id="sMidi">MIDI in</button>
 <label>Velocity<input id="sVel" type="range" min="1" max="127" value="98"></label>
 <label>Steal<select id="sWhole"><option>Whole note</option><option>One layer</option></select></label>
 <label><input id="sWet" type="checkbox"> Ember FX</label>
 </section>
 <div class="sMetrics"><span id="sVoice"></span><span id="sStats"></span></div>
 <section class="sTools"><button id="sSave" class="sAccent">Save index</button><button id="sAdd">Add to set</button><button id="sSet"></button><button id="sClear">Clear set</button></section>
 <details class="sRange sPolicy"><summary>Voice limits</summary><label>Layers<input id="sLimit" type="number" min="1" max="16" value="12"></label>
 <label>Streaming<select id="sRate"><option value="0">Unlimited</option><option value="600">600 kB/s</option><option value="800">800 kB/s</option><option value="1000">1 MB/s</option></select></label>
 <p>Release older voices first when new notes need more data. The browser estimates demand from pitch and sample format.</p></details>
 <p id="sBudget"></p><p id="sWarnings"></p>
 </div>`;
  document.body.append(dlg);
  dialogHeader(dlg);
  dlg.showModal();
  const $ = (q) => dlg.querySelector(q);
  $("h2").textContent = title;
  const choice = $("#sPreset"),
    status = $(".sStatus"),
    ready = $("#sReady"),
    ctx = $("canvas").getContext("2d");
  const sf = /\.sf[23]$/i.test(path);
  const paths = sf
    ? [path]
    : [...files.keys()].filter(
        (p) =>
          p === path || (p.startsWith(path + "/") && /\.dspreset$/i.test(p)),
      );
  (sf ? patches : paths.map((p) => p.split("/").pop().slice(0, -9))).forEach(
    (value, i) => choice.add(new Option(value, i)),
  );
  let audio,
    vm,
    pack,
    scheduling = 0,
    base = 60,
    bytes = 0,
    start = 0,
    seq = 0,
    midi,
    selected = 0,
    last = -1;
  const down = new Map(),
    timeouts = [],
    nodes = new Set();
  const updateSet = () => {
    $("#sSet").disabled = $("#sClear").disabled = !collection.length;
    $("#sSet").textContent = "Save set · " + collection.length;
    const info = $("#sBudget");
    if (!pack) {
      info.textContent = "";
      return;
    }
    const report = (label, p) =>
      label +
      " · " +
      size(p.bytes.length) +
      " · " +
      p.sources.length +
      (p.sources.length === 1 ? " file" : " files") +
      (p.bytes.length > 16384 || p.sources.length > 64
        ? " · over board A’s limit (16 KiB, 64 files). Try a smaller key range."
        : " · fits A’s index" +
          (p.presets.reduce((n, pr) => n + pr.zones.length, 0) > 128
            ? " · starts on demand above 128 regions"
            : ""));
    info.textContent =
      report("Current", pack) +
      (collection.length ? "  /  " + report("Set", palette(collection)) : "");
  };
  updateSet();
  function stop() {
    scheduling++;
    start = 0;
    last = -1;
    down.clear();
    for (const t of timeouts) clearTimeout(t);
    timeouts.length = 0;
    for (const node of nodes) node.stop();
    nodes.clear();
    vm?.send(176, 120, 0);
    $("#sPlay").textContent = "▶ Phrase";
    for (const key of dlg.querySelectorAll(".held"))
      key.classList.remove("held");
  }
  function fail(e) {
    stop();
    status.textContent = e.message;
    status.classList.add("sError");
  }
  const detach = onSilence(() => {
    stop();
    if (!ready.hidden)
      $("#sVoice").textContent = soundEnabled()
        ? "Play " + note(base) + " with A"
        : "Enable sound in the header to play.";
  });
  dlg.onclose = () => {
    detach();
    seq++;
    stop();
    if (midi) midi.onmidimessage = null;
    dlg.remove();
    if (current === dlg) current = null;
  };
  $("#sClose").onclick = () => dlg.close();
  function graph() {
    const p = pack.presets[selected];
    ctx.clearRect(0, 0, 1024, 148);
    const small = ctx.canvas.clientWidth < 450;
    ctx.font = small ? "32px system-ui" : "20px system-ui";
    ctx.fillStyle = "#abcabe";
    for (let i = 0; i < 128; i += 12) {
      if (!small || i % 24 === 0) ctx.fillText(note(i), i * 8, 144);
      ctx.fillRect(i * 8, 0, 1, 118);
    }
    const region = vm.region(),
      first = pack.presets
        .slice(0, selected)
        .reduce((a, p) => a + p.zones.length, 0);
    for (const [i, z] of p.zones.entries()) {
      ctx.fillStyle =
        last >= 0 && region === first + i
          ? "#dbff75"
          : z.tail & 1
            ? "#ffab74b0"
            : "#5fcbb067";
      ctx.fillRect(
        8 * z.lo,
        116 - z.high * 0.89,
        (z.hi + 1 - z.lo) * 8 - 1,
        (z.high - z.low + 1) * 0.89,
      );
    }
    if (last >= 0) {
      ctx.fillStyle = "white";
      ctx.fillRect(last * 8 + 3, 0, 2, 118);
    }
  }
  async function pump(token) {
    try {
      while (
        vm?.active() &&
        token === scheduling &&
        start < audio.currentTime + 0.046
      ) {
        const local = vm;
        const buffer = audio.createBuffer(2, 512, 48000);
        for (let j = 0; j < 8; j++) {
          await fill(
            local,
            pack,
            (n) => (bytes += n),
            64,
            () => scheduling === token,
          );
          if (token !== scheduling) return;
          const left = local.render($("#sWet").checked),
            right = local.right();
          for (const [ch, ptr] of [
            [0, left],
            [1, right],
          ]) {
            const src = new Int16Array(local.memory.buffer, ptr, 64),
              dest = buffer.getChannelData(ch);
            for (let k = 0; k < 64; k++) dest[64 * j + k] = src[k] / 32768;
          }
        }
        const node = audio.createBufferSource();
        node.buffer = buffer;
        node.connect(output());
        nodes.add(node);
        node.onended = () => nodes.delete(node);
        start = Math.max(start, audio.currentTime + 0.004);
        node.start(start);
        start += buffer.duration;

        const counts = new Uint32Array(vm.memory.buffer, vm.counts(), 9);
        $("#sReading").textContent =
          size(bytes) +
          " read · " +
          vm.active() +
          (vm.active() === 1 ? " layer" : " layers");
        $("#sStats").textContent =
          counts[4] + " starved blocks · " + counts[3] + " stolen layers";
      }
      if (token === scheduling) {
        if (vm?.active()) setTimeout(() => pump(token), 8);
        else start = 0;
      }
    } catch (e) {
      if (token === scheduling) fail(e);
    }
  }
  function send(command, key, value) {
    if (!ready.hidden && vm) {
      if ((command & 240) === 192) {
        const bank = pack.presets[selected].bank;
        const id = pack.presets.findIndex(
          (p) => p.bank === bank && p.program === key,
        );
        if (id >= 0 && vm.selectProgram(id)) {
          selected = id;
          if (pack.reloaded) choice.selectedIndex = id;
          last = -1;
          $("#sMap").textContent =
            pack.presets[id].zones.length +
            " regions · " +
            size(pack.bytes.length) +
            " index";
          graph();
        }
        return;
      }
      if (!soundEnabled()) {
        $("#sVoice").textContent = "Enable sound in the header to play.";
        return;
      }
      audio ??= audioContext();
      if (audio.state === "suspended") audio.resume().catch(fail);
      const stats = new Uint32Array(vm.memory.buffer, vm.counts(), 9),
        attacks = stats[1];
      vm.send(command, key, value);
      if ((command & 240) === 144 && value) {
        last = stats[1] > attacks ? key : -1;
        $("#sVoice").textContent =
          note(key) +
          " · velocity " +
          value +
          " · " +
          (last >= 0 ? "region " + (1 + vm.region()) : "unmapped");
        graph();
      }
      if (!start && vm.active()) {
        start = audio.currentTime + 0.001;
        pump(++scheduling);
      }
    }
  }
  function hit(id, key) {
    if (down.has(id)) return;
    down.set(id, key);
    $("#sNotes").children[key - base]?.classList.add("held");
    send(144, key, +$("#sVel").value);
  }
  function up(id) {
    const k = down.get(id);
    if (k == null) return;
    down.delete(id);
    send(128, k, 0);
    $("#sNotes").children[k - base]?.classList.remove("held");
  }
  function keys() {
    $("#sNotes").replaceChildren();
    for (let i = 0; i < letters.length; i++) {
      const n = base + i,
        b = document.createElement("button");
      b.className = note(n).includes("♯") ? "black" : "";
      b.textContent = letters[i].toUpperCase();
      b.title = note(n);
      b.ariaLabel = note(n);
      b.onpointerdown = (e) => {
        e.preventDefault();
        b.setPointerCapture(e.pointerId);
        hit(e.pointerId, n);
      };
      b.onlostpointercapture = (e) => up(e.pointerId);
      b.onclick = (e) => {
        if (e.detail === 0) {
          hit("click", n);
          timeouts.push(setTimeout(() => up("click"), 260));
        }
      };
      $("#sNotes").append(b);
    }
  }
  for (const [id, n] of [
    ["#sDown", -12],
    ["#sUp", 12],
  ])
    $(id).onclick = () => {
      stop();
      base = Math.min(108, Math.max(0, base + n));
      keys();
    };
  dlg.onkeydown = (e) => {
    if (
      e.ctrlKey ||
      e.altKey ||
      e.metaKey ||
      e.target.matches("select:focus-visible")
    )
      return;
    const i = letters.indexOf(e.key.toLowerCase());
    if (i >= 0 && !e.repeat && !ready.hidden) {
      e.preventDefault();
      hit(e.code, base + i);
    }
  };
  dlg.onkeyup = (e) => up(e.code);
  window.addEventListener("blur", stop);
  dlg.addEventListener("close", () => window.removeEventListener("blur", stop));
  $("#sPlay").onclick = () => {
    if (timeouts.length) {
      stop();
      return;
    }
    if (!soundEnabled()) {
      $("#sVoice").textContent =
        "Enable sound in the header, then press Phrase.";
      return;
    }
    const z = pack.presets[selected].zones.find((z) => !(z.tail & 1));
    if (!z) return;
    $("#sPlay").textContent = "■ Stop";
    const root = clampNote(z.root, z);
    [0, 7, 12, 3, 7, 0].forEach((n, i) => {
      const key =
        root + n <= 127 &&
        pack.presets[selected].zones.some(
          (a) => a.lo <= root + n && root + n <= a.hi,
        )
          ? root + n
          : root;
      const attack = () =>
        send(
          144,
          key,
          Math.max(z.low, Math.min(z.high, [64, 80, 113, 55, 94, 105][i])),
        );
      if (i) timeouts.push(setTimeout(attack, i * 220));
      else attack();
      timeouts.push(setTimeout(() => send(128, key, 0), i * 220 + 205));
    });
    timeouts.push(
      setTimeout(() => {
        timeouts.length = 0;
        $("#sPlay").textContent = "▶ Phrase";
      }, 1340),
    );
  };
  function clampNote(key, z) {
    return Math.max(z.lo, Math.min(z.hi, key));
  }
  $("#sMidi").onclick = async () => {
    try {
      if (midi) {
        midi.onmidimessage = null;
        midi = null;
        stop();
        $("#sMidi").textContent = "MIDI in";
        return;
      }
      if (!navigator.requestMIDIAccess) throw Error("Web MIDI unavailable");
      if (soundEnabled()) {
        audio ??= audioContext();
        await audio.resume();
      }
      const access = await navigator.requestMIDIAccess();
      if (!dlg.open) return;
      midi = access.inputs.values().next().value;
      if (!midi) throw Error("Connect a MIDI input first");
      midi.onmidimessage = (e) => send(...e.data);
      $("#sMidi").textContent = "MIDI on";
    } catch (e) {
      fail(e);
    }
  };
  function activate() {
    stop();
    bytes = 0;
    const addr = vm.image();
    if (pack.bytes.length > 1048576) throw Error("Select a smaller preset");
    new Uint8Array(vm.memory.buffer, addr, pack.bytes.length).set(pack.bytes);
    if (
      !vm.load(
        pack.bytes.length,
        selected,
        +$("#sLimit").value,
        !$("#sWhole").selectedIndex,
      )
    )
      throw Error("Invalid index ranges");
    vm.budget(+$("#sRate").value);
    const p = pack.presets[selected];
    const center = p.zones.some((z) => z.lo <= 60 && z.hi >= 60)
      ? 60
      : clampNote(p.zones[0].root, p.zones[0]);
    base = Math.min(108, Math.floor(center / 12) * 12);
    keys();
    $("#sMap").textContent =
      p.zones.length +
      (p.zones.length === 1 ? " region · " : " regions · ") +
      size(pack.bytes.length) +
      " index";
    $("#sVoice").textContent = "Play " + note(base) + " with A";
    $("#sStats").textContent = $("#sLimit").value + " layers · 48 kHz";
    $("#sReading").textContent = "0 B read";
    $("#sWarnings").textContent = pack.warnings.join(" · ");
    $("#sAdd").disabled = !!pack.reloaded;
    status.textContent =
      size(pack.sources.reduce((a, f) => a + f.file.size, 0)) +
      " of originals stay in place. No samples in the download.";
    updateSet();
    ready.hidden = false;
    graph();
    $("#sPlay").focus();
  }
  $("#sWhole").onchange = activate;
  $("#sLimit").onchange = () => {
    $("#sLimit").value = String(
      Math.max(1, Math.min(16, Math.floor(+$("#sLimit").value))),
    );
    activate();
  };
  $("#sRate").onchange = () => vm.budget(+$("#sRate").value);
  choice.onchange = () => {
    stop();
    if (pack?.reloaded) {
      selected = choice.selectedIndex;
      activate();
    } else {
      ready.hidden = true;
      status.textContent = "Prepare the new preset to play it.";
    }
  };
  async function make(input) {
    const token = ++seq;
    stop();
    ready.hidden = true;
    status.classList.remove("sError");
    status.textContent = "Checking the originals locally…";
    choice.disabled = $("#sMake").disabled = $("#sOpen").disabled = true;
    try {
      vm = await engine();
      const i = choice.selectedIndex;
      selected = 0;
      if (!input)
        pack = keyRange(
          await prepare(files, sf ? path : paths[i], sf ? i : undefined),
          $("#sLo").valueAsNumber,
          $("#sHi").valueAsNumber,
        );
      else {
        if (input.size > 1048576) throw Error("Index exceeds 1 MiB");
        pack = await reopen(new Uint8Array(await input.arrayBuffer()), files);
        const data = new DataView(pack.bytes.buffer),
          u = (o) => data.getUint16(o, true);
        if (!u(14) || u(16) > pack.bytes.length / 48)
          throw Error("Invalid program table");
        if (!vm.load) throw Error("Missing renderer");
        new Uint8Array(vm.memory.buffer, vm.image(), pack.bytes.length).set(
          pack.bytes,
        );
        if (!vm.load(pack.bytes.length, 0, 12, 1))
          throw Error("Invalid index ranges");
        pack.reloaded = true;
        pack.warnings = [];
        pack.presets = [];
        choice.replaceChildren();
        for (let j = 0; j < u(14); j++) {
          const o = 32 + 12 * (u(12) + j),
            at = data.getUint32(o + 8, true),
            zones = [];
          const label = new TextDecoder().decode(
            pack.bytes.subarray(at, pack.bytes.indexOf(0, at)),
          );
          for (let r = u(o + 4); r < u(o + 4) + u(o + 6); r++) {
            const [lo, hi, low, high, root, , , , tail] = pack.bytes.slice(
              32 + 12 * (u(12) + u(14)) + 48 * r + 36,
              32 + 12 * (u(12) + u(14)) + 48 * r + 48,
            );
            zones.push({ lo, hi, low, high, root, tail });
          }
          pack.presets.push({ bank: u(o), program: u(o + 2), zones });
          choice.add(new Option(label, j));
        }
      }
      if (seq !== token) return;
      activate();
    } catch (e) {
      fail(e);
    } finally {
      choice.disabled = false;
      $(".sRange").hidden = !!pack?.reloaded;
      $("#sMake").disabled = !!pack?.reloaded;
      $("#sOpen").disabled = false;
    }
  }
  for (const field of ["#sLo", "#sHi"])
    $(field).onchange = () => {
      if (!pack?.reloaded) {
        stop();
        ready.hidden = true;
        status.textContent = "Prepare to apply the new key range.";
      }
    };
  $("#sMake").onclick = () => make();
  $("#sOpen").onclick = () => $("#sFile").click();
  $("#sFile").onchange = () => {
    const f = $("#sFile").files[0];
    if (f) make(f);
    $("#sFile").value = "";
  };
  $("#sSave").onclick = () => save(pack.bytes, title);
  $("#sAdd").onclick = () => {
    try {
      palette([...collection, pack]);
    } catch (e) {
      fail(e);
      return;
    }
    collection.push(pack);
    $("#sAdd").disabled = true;
    updateSet();
  };
  $("#sClear").onclick = () => {
    collection = [];
    $("#sAdd").disabled = !!pack?.reloaded;
    updateSet();
  };

  $("#sSet").onclick = () => {
    try {
      save(palette(collection).bytes, "miniMIDI-set");
    } catch (e) {
      fail(e);
    }
  };
}
