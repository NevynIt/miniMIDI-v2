const blobs = STUDIO_ASSETS;
await new Promise((resolve) => document.addEventListener("DOMContentLoaded", resolve, { once: true }));
const by = (id) => document.getElementById(id);
const decode = (i) => Uint8Array.from(atob(blobs[i]), (c) => c.charCodeAt(0));
const factory = window.Crossing;
const x = await factory({ wasmBinary: decode(0) });
async function validate(file) {
  const candidate = await factory({ wasmBinary: decode(0) });
  const p = candidate._buffer(file.length);
  candidate.HEAPU8.set(file, p);
  if (!candidate._loadProject()) throw Error("Board returned an invalid project");
  const v = candidate._buffer(2048);
  candidate._view(v, v + 1500, 0);
  return { gen: candidate.HEAP32[v / 4 + 19] };
}
window.bindBoard = (slot, program) => crossingBoard((id) => by("x-" + id), slot, program);
function push(b) {
  const p = x._buffer(b.length);
  x.HEAPU8.set(b, p);
}
for (let i = 0; i < 2; i++) {
  push(decode(i + 1));
  if (!x._install(i)) throw Error("Missing bank " + i);
}
const reason = () => {
  const p = x._message();
  return new TextDecoder().decode(x.HEAPU8.subarray(p, x.HEAPU8.indexOf(0, p)));
};
let note = "",
  recovery = "",
  dirty = false,
  running = true,
  peak = 0,
  ctx,
  next = 0,
  gaps = 0,
  db;
const active = new Set(),
  trims = Array(64).fill(100);
function pref(k) {
  try {
    return localStorage.getItem(k);
  } catch {
    return null;
  }
}
function put(k, v) {
  try {
    localStorage.setItem(k, v);
  } catch {
    note = "Storage unavailable";
  }
}
let silent = pref("minimidi.sound") !== "on";
function hush() {
  for (const source of active) {
    source.disconnect();
    source.stop();
  }
  active.clear();
  next = 0;
}
function gate(on) {
  silent = on;
  x._mute(+on);
  if (on) hush();
}
gate(silent);
function unlock() {
  if (silent || !running) return;
  ctx ??= new AudioContext({ sampleRate: 48000 });
  if (ctx.state === "suspended") ctx.resume().catch((e) => (note = e.message));
}
for (const type of ["pointerdown", "keydown", "click"])
  document.addEventListener(
    type,
    (e) => {
      if (e.isTrusted && !e.target.closest("#sound")) unlock();
    },
    true,
  );
addEventListener("storage", (e) => {
  if (!e.key || e.key === "minimidi.sound") gate(pref("minimidi.sound") !== "on");
});
addEventListener("pageshow", () => gate(pref("minimidi.sound") !== "on"));
function state(panel = 0) {
  const p = x._buffer(2048);
  x._view(p, p + 1500, panel);
  return [Array.from(x.HEAP32.slice(p / 4, p / 4 + 352)), x.HEAPU8.slice(p + 1500, p + 1793)];
}
function save() {
  const n = x._storeProject();
  if (!n) throw Error(reason() || "Finish recording first");
  const p = x._projectData();
  return x.HEAPU8.slice(p, p + n);
}
function open(b, mix = false) {
  if (!b?.length) throw Error("No saved project");
  push(b);
  if (!x._loadProject()) throw Error(reason() || "Invalid project");
  hush();
  x._cmd(0, +running, 0, 0);
  if (mix && !x._cmd(31, 0, 0, 0)) note = reason();
  for (const role of routes.values()) x._cmd(20, role, 1, 0);
  dirty = true;
}
function store(k, data) {
  return new Promise((resolve, reject) => {
    if (!db) return reject(Error("Storage unavailable · Export MMP to keep edits"));
    const tx = db.transaction("songs", data ? "readwrite" : "readonly"),
      s = tx.objectStore("songs");
    const req = data ? s.put(data, k) : s.get(k);
    tx.oncomplete = () => resolve(req.result);
    tx.onabort = () => reject(tx.error || Error("Storage failed"));
  });
}
function checkpoint() {
  if (!dirty || !db) return;
  try {
    const data = save();
    dirty = false;
    store("last", data)
      .then(() => (recovery = "Last song saved locally"))
      .catch((e) => {
        recovery = e.message;
        dirty = true;
      });
  } catch {
    recovery = "Finish the take to update recovery";
  }
}
const routes = new Map();
try {
  db = await new Promise((resolve, reject) => {
    const req = indexedDB.open("miniMIDI.Studio.15", 1);
    req.onupgradeneeded = () => req.result.createObjectStore("songs");
    req.onsuccess = () => resolve(req.result);
    req.onerror = () => reject(req.error);
  });
  const data = await store("last");
  open(data || decode(3));
  recovery = data ? "Last song restored · stopped" : "Crossing ready";
} catch (e) {
  open(decode(3));
  recovery = e.message;
}
dirty = false;
setInterval(checkpoint, 500);
addEventListener("pagehide", () => {
  checkpoint();
  hush();
});
document.addEventListener("visibilitychange", () => {
  if (document.hidden) checkpoint();
});
let midi,
  inputs = [],
  lamps;
function ports() {
  inputs = Array.from(midi.inputs.values()).filter((v) => v.state !== "disconnected");
  for (const [input, role] of routes)
    if (!inputs.includes(input)) {
      input.onmidimessage = null;
      routes.delete(input);
      x._cmd(20, role, 0, 0);
    }
  for (const id of ["mout", "lamp"]) {
    const el = by(id),
      old = el.value;
    el.replaceChildren(new Option("Off", ""));
    for (const out of midi.outputs.values())
      if (out.state !== "disconnected") el.add(new Option(out.name, out.id));
    el.value = old;
  }
  lamps = null;
}
by("scan").onclick = async () => {
  try {
    midi = await navigator.requestMIDIAccess();
    midi.onstatechange = ports;
    ports();
    note = "Select an input ID and assign";
  } catch (e) {
    note = e.message;
  }
};
by("lamp").onchange = () => (lamps = null);
function assign(i, role) {
  const port = inputs[i];
  if (!port) {
    note = "Choose MIDI ports and an input ID";
    return;
  }
  if (role && Array.from(routes.values()).includes(role)) {
    note = "Unassign the existing port first";
    return;
  }
  const old = routes.get(port);
  if (old) {
    port.onmidimessage = null;
    routes.delete(port);
    x._cmd(20, old, 0, 0);
  }
  if (role && x._cmd(20, role, 1, 0)) {
    routes.set(port, role);
    port.onmidimessage = ({ data }) => {
      if (running && data.length <= 3) act(role, data[0], data[1] || 0, data[2] || 0);
    };
  }
}
function allOff() {
  const out = midi?.outputs.get(by("mout").value);
  if (out)
    try {
      for (let i = 0; i < 16; i++) {
        out.send([176 + i, 64, 0]);
        out.send([176 + i, 123, 0]);
      }
    } catch (e) {
      note = e.message;
    }
}
function output() {
  const p = x._buffer(2048),
    n = x._drain(p, 512);
  const out = midi?.outputs.get(by("mout").value);
  if (out)
    for (const word of x.HEAP32.subarray(p / 4, p / 4 + n)) {
      const s = word >>> 16;
      const length =
        s >= 248 || s === 246 ? 1 : s === 242 ? 3 : s === 241 || s === 243 || (s & 224) === 192 ? 2 : 3;
      out.send([s, (word >> 8) & 255, word & 255].slice(0, length));
    }
}
function tick() {
  if (!running) return;
  const p = x._render(),
    samples = x.HEAP16.subarray(p / 2, p / 2 + 960);
  for (const v of samples) peak = Math.max(peak, Math.abs(v));
  if (!silent && ctx?.state === "running") {
    const b = ctx.createBuffer(2, 480, 48000);
    for (let ch = 0; ch < 2; ch++) {
      const a = b.getChannelData(ch);
      for (let i = 0; i < 480; i++) a[i] = samples[2 * i + ch] / 32768;
    }
    if (next < ctx.currentTime || next > ctx.currentTime + 0.15) {
      if (next) gaps++;
      next = ctx.currentTime + 0.05;
    }
    const src = ctx.createBufferSource();
    src.buffer = b;
    src.connect(ctx.destination);
    active.add(src);
    src.onended = () => active.delete(src);
    src.start(next);
    next += 0.01;
  }
  try {
    output();
  } catch (e) {
    note = e.message;
    by("mout").value = "";
  }
}
setInterval(tick, 10);
function act(op, a = 0, b = 0, c = 0) {
  if (!running) {
    note = "Restart with Enable sound";
    return false;
  }
  if (op === 1) {
    hush();
    allOff();
  }
  const ok = x._cmd(op, a, b, c);
  note = reason() || (!ok ? "Action unavailable" : "");
  if (ok) {
    if (![12, 19, 27, 33, 102].includes(op)) dirty = true;
    if (op === 32) {
      trims[a] = b;
      put("studio15.levels", JSON.stringify(trims));
    }
  }
  return !!ok;
}
try {
  JSON.parse(pref("studio15.levels") || "[]")
    .slice(0, 64)
    .forEach((n, i) => {
      if (x._cmd(32, i, n, 0)) trims[i] = n;
    });
} catch {}
async function file(op, dest) {
  try {
    note = "";
    if (op === 0 || op === 6) open(decode(op === 0 ? 3 : 4 + dest), op === 6);
    else if (op === 1 || op === 3) await store(op === 3 ? "boot" : "slot" + dest, save());
    else if (op === 2 || op === 7) open(await store(op === 7 ? "boot" : "slot" + dest));
    else if (op === 4) {
      const el = document.createElement("input");
      el.type = "file";
      el.accept = ".mmp";
      el.onchange = async () => {
        try {
          open(new Uint8Array(await el.files[0].arrayBuffer()));
          checkpoint();
          note = "Opened · stopped";
        } catch (e) {
          note = e.message;
        }
      };
      el.click();
      return;
    } else if (op === 5) {
      const el = document.createElement("a");
      el.href = URL.createObjectURL(new Blob([save()]));
      el.download = "Studio15.mmp";
      el.click();
      setTimeout(() => URL.revokeObjectURL(el.href), 30000);
    }
    checkpoint();
    note ||= "Project ready";
  } catch (e) {
    note = e.message;
  }
}
by("mout").onpointerdown = allOff;
window.Crossing = {
  act,
  file,
  assign,
  silent: () => silent,
  selected: () => pref("studio15.screen") || "",
  select: (s) => put("studio15.screen", s),
  drumLevel: (i) => trims[i],
  profile(i, write) {
    const k = "studio15.profile" + i;
    if (write) put(k, JSON.stringify(state()[0].slice(21, 24)));
    else if (pref(k)) {
      const [count, split, pedals] = JSON.parse(pref(k));
      act(17, count, pedals, split);
    }
  },
  landscape(on) {
    if (on) document.documentElement.requestFullscreen?.().catch(() => (note = "Use the expanded grid"));
    else if (document.fullscreenElement) document.exitFullscreen();
  },
  mute(off) {
    gate(off);
    put("minimidi.sound", off ? "off" : "on");
    unlock();
  },
  sound(on) {
    checkpoint();
    if (!on) allOff();
    running = on;
    x._cmd(0, +on, 0, 0);
    if (on) this.mute(false);
    else gate(true);
  },
  snapshot() {
    const [v, f] = state(),
      amp = peak;
    peak = 0;
    const lamp = midi?.outputs.get(by("lamp").value);
    if (lamp)
      try {
        const next = state(1)[1];
        for (let j = 0; j < 220; j += 4)
          if (!lamps || lamps[j + 3] !== next[j + 3] || lamps[j + 1] !== next[j + 1])
            lamp.send(next.slice(j + 1, j + 4));
        lamps = next;
      } catch (e) {
        note = e.message;
        by("lamp").value = "";
      }
    const usb = inputs.map((p, i) => i + " · " + p.name + " → " + (routes.get(p) || "free")).join("\n");
    return JSON.stringify([v, btoa(String.fromCharCode(...f)), amp, gaps, note, usb, silent, recovery]);
  },
};
launchStudio();
