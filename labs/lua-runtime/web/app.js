"use strict";
const $ = (id) => document.getElementById(id);
const icons = {
  stop: "M7 3h10l4 4v10l-4 4H7l-4-4V7Z M9 9h6v6H9Z",
  wave: "M2 12h3l3-9 5 18 3-13 3 4h3",
  swap: "M3 8h17l-4-4 M21 16H4l4 4",
  code: "M8 6l-6 6 6 6 M16 6l6 6-6 6 M14 3l-4 18",
  terminal: "M4 5l7 7-7 7 M12 19h8",
  save: "M4 3h13l4 4v14H4z M8 3v6h8V3 M8 21v-8h8v8",
  play: "M6 4l13 8-13 8Z",
  download: "M12 3v12m-5-5 5 5 5-5 M4 15v5h16v-5",
  file: "M3 6h7l3 3h8v11H3Z",
  enter: "M20 5v10H4m5-5-5 5 5 5",
  binary: "M4 5h5v6H4zM15 5h2v6 M4 15h2v6M15 15h5v6h-5z",
};
function icon(k) {
  return (
    '<svg width="16" height="16" viewBox="0 0 24 24" fill="' +
    (k === "play" ? "currentColor" : "none") +
    '" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round" stroke-linecap="round" aria-hidden="true"><path d="' +
    icons[k] +
    '"/></svg>'
  );
}
document.querySelectorAll("i[data-icon]").forEach((e) => (e.outerHTML = icon(e.dataset.icon)));
const utf = new TextEncoder(),
  text = new TextDecoder();
let toastTimer;
function notify(msg) {
  $("toast").textContent = msg;
  $("toast").hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => ($("toast").hidden = true), 3200);
}
function button(title, fn) {
  let e = document.createElement("button");
  e.textContent = title;
  e.className = "plain";
  e.onclick = fn;
  return e;
}
function html(s) {
  return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
}
function hex(bytes) {
  return Array.from(bytes, (b) => b.toString(16).padStart(2, "0")).join(" ");
}
function unhex(s) {
  s = s.replace(/\s+/g, "");
  if (!/^([0-9a-f]{2})*$/i.test(s)) throw Error("Use two hex digits per byte.");
  return Uint8Array.from(s.match(/../g) || [], (b) => parseInt(b, 16));
}
function download(file, data) {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([data]));
  a.download = file;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}
function pick(fn) {
  let i = $("filePicker");
  i.value = "";
  i.onchange = async () => {
    if (i.files.length) {
      let f = i.files[0];
      if (f.size > 1048576) return notify("File exceeds 1 MiB");
      fn(f.name, new Uint8Array(await f.arrayBuffer()));
    }
  };
  i.click();
}
function dialog(title, content, accept) {
  $("dialogTitle").textContent = title;
  $("dialogBody").replaceChildren(content);
  $("actions").hidden = !accept;
  $("modal").returnValue = "cancel";
  $("modal").onclose = () => {
    if ($("modal").returnValue === "default" && accept) accept();
  };
  $("modal").showModal();
}
function question(title, value, accept) {
  let e = document.createElement("input");
  e.value = value;
  e.setAttribute("aria-label", title);
  dialog(title, e, () => accept(e.value));
  e.focus();
  e.select();
}
function guide() {
  let e = document.createElement("div");
  e.innerHTML =
    "<p><b>1 · Make a sound.</b> Select Enable sound, then run orbit.lua. The native pattern keeps playing with the Lua heap back at zero. Try the DSP VM patches or play A–K. Panic stops the pattern and held notes. Stop any running scripts in Trace.</p>" +
    "<p><b>2 · Try three consoles.</b> Open Lua on USB CDC. Enter <code>x=42</code> then <code>?x</code>. Try the same query on another port. Use <code>:status</code> inside Lua, Ctrl-C to interrupt, and <code>exit</code> to release the shell. Use ↑ and ↓ for history.</p>" +
    "<p><b>3 · Inspect bytes.</b> In Binary lab, pack a record and change the read format or select a byte as the offset. The lab uses an independent disposable Lua workspace. The three Studio ports share one instrument.</p>" +
    "<p><b>4 · Keep a take.</b> Save the editor to <code>/sd/boot.lua</code>, then restart in Files. Export your .lua and .mml files before closing the page. These folders are examples in memory.</p>" +
    "<p>Trace records commands and keyboard input including source. Replays use current files and the original settings. Run trusted scripts only. This instrument simulates USB and UART connections in your browser.</p>";
  dialog("Quick guide", e);
}
$("guide").onclick = guide;
$("credits").onclick = () => dialog("Credits & licenses", $("license").content.cloneNode(true));
function colorCode() {
  let src = $("code").value,
    rx =
      /--[^\n]*|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\b(?:local|function|for|in|do|end|if|then|else|while|return|nil|true|false|and|or|not|break|elseif|repeat|until)\b|\b(?:0x[\da-fA-F]+|\d+(?:\.\d+)?)\b|[A-Za-z_]\w*(?=\s*\()/g;
  let out = "",
    i = 0;
  for (let m of src.matchAll(rx)) {
    let w = m[0],
      k = w.startsWith("--")
        ? "cm"
        : /^['"]/.test(w)
          ? "st"
          : /^\d/.test(w)
            ? "num"
            : /^\s*\(/.test(src.slice(m.index + w.length))
              ? "fn"
              : "kw";
    out += html(src.slice(i, m.index)) + '<span class="' + k + '">' + html(w) + "</span>";
    i = m.index + w.length;
  }
  $("pretty").innerHTML = out + html(src.slice(i)) + "\n";
  $("numbers").textContent =
    src
      .split("\n")
      .map((_, i) => i + 1)
      .join("\n") + "\n";
  syncScroll();
}
function syncScroll() {
  $("numbers").scrollTop = $("pretty").scrollTop = $("code").scrollTop;
  $("pretty").scrollLeft = $("code").scrollLeft;
}
$("code").onscroll = syncScroll;
$("code").oninput = colorCode;
$("code").onkeydown = (e) => {
  if (e.key === "Tab") {
    e.preventDefault();
    $("code").setRangeText("  ", $("code").selectionStart, $("code").selectionEnd, "end");
    colorCode();
  }
  if ((e.ctrlKey || e.metaKey) && e.key === "Enter") {
    e.preventDefault();
    $("run").click();
  }
};
function bridge(m) {
  const wrap = (name, ...args) =>
    m.cwrap(
      name,
      "number",
      args.map((a) => (a === "s" ? "string" : "number")),
    );
  const call = wrap("command", 0, "s", 0),
    read = wrap("readFile", "s"),
    list = wrap("list", "s"),
    put = wrap("storeFile", "s", 0, 0);
  const bytes = (ptr) => m.HEAPU8.slice(ptr, ptr + m._bytes());
  function pass(data, fn) {
    let ptr = m._malloc(data.length + 1);
    try {
      m.HEAPU8.set(data, ptr);
      return fn(ptr, data.length);
    } finally {
      m._free(ptr);
    }
  }
  return {
    m,
    call,
    stat: m._stat,
    adjust: wrap("adjust", "s", 0),
    info: (i) => bytes(m._info(i)),
    pull: (p) => bytes(m._pull(p)),
    list: (path) =>
      text
        .decode(bytes(list(path)))
        .split("\n")
        .filter(Boolean),
    read: (path) => {
      let p = read(path);
      return p ? bytes(p) : null;
    },
    put: (path, v) => pass(v, (p, n) => put(path, p, n)),
    remove: (path) => put(path, 0, -1),
    install: (data) => pass(data, m._importImage),
    receive: (p, data) => pass(data, (ptr, n) => m._receive(p, ptr, n)),
  };
}
async function bootStudio() {
  const engine = bridge(await MiniMidi());
  const { m, stat, call, adjust } = engine;
  let page = "studio",
    port = 0,
    mode = 0,
    log = ["", "", ""],
    inputs = ["", "", ""],
    history = [[], [], []],
    index = [0, 0, 0];
  let output = new Float32Array(1024),
    viewLive = false;
  let recording = false,
    playing = false,
    events = [],
    base = null,
    samples = [],
    origin = 0,
    playStart = 0,
    queue = [];
  let currentFile = "",
    folder = "/",
    lastStatus = "",
    prevMode = [0, 0, 0],
    requested = new Set();
  const names = ["USB CDC", "UART 0", "UART 1"],
    modes = ["Native console", "Lua shell", "Running once", "Background", "Startup"];
  const amountSettings = {
    dry: ["Tempo", "bpm", 30, 240, 1],
    lowpass: ["Cutoff", "cutoff", 200, 9600, 1],
    drive: ["Amount", "amount", 0, 1, 0.01],
    ring: ["Carrier", "carrier", 20, 640, 1],
    echo: ["Feedback", "feedback", 0, 1, 0.01],
  };
  const clock = () => Math.floor(performance.now());
  function dispatch(type, ...args) {
    if (recording && events.length < 2000) events.push([clock() - origin, type, ...args]);
    if (type === "cmd") {
      let [p, s, kind, label] = args;
      if (stat(40 + p)) {
        append(p, "TX disabled · port is receiving binary input\n", "err");
        return;
      }
      append(
        p,
        (kind ? "▶ " + label : (stat(20 + p) === 1 ? "Lua" : "miniMIDI") + "> " + s) + "\n",
        "input",
      );
      const before = stat(5);
      const accepted = call(p, s, kind);
      if (!accepted && kind && before === stat(5)) notify("Close the shell or choose In shell.");
      if (accepted && kind === 2) requested.add(p);
    } else if (type === "midi") m._midi(...args);
    else if (type === "param") adjust(...args);
    else if (type === "stop") m._stop(...args);
    else if (type === "binary") engine.receive(args[0], unhex(args[1]));
    readOutput();
  }
  function append(p, data, style) {
    log[p] =
      log[p] +
      (style ? "<" + (style === "err" ? "strong" : style === "input" ? "span" : "em") + ">" : "") +
      html(data) +
      (style ? "</" + (style === "err" ? "strong" : style === "input" ? "span" : "em") + ">" : "");
    if (log[p].length > 38000) log[p] = log[p].slice(-30000);
    if (p === port) showLog();
    else $("ports").children[p].classList.add("unread");
  }
  function showLog() {
    $("log").innerHTML = log[port];
    $("log").scrollTop = $("log").scrollHeight;
  }
  function readOutput() {
    for (let p = 0; p < 3; p++) {
      let b = engine.pull(p);
      if (!b.length) continue;
      let s = stat(40 + p) ? "TX  " + hex(b) + "\n" : text.decode(b);
      append(p, s, s.includes("ERR") ? "err" : "");
      // The tagged UART example sends a big-endian pitch and Pascal string.
      if (stat(40 + p) && b[0] === 165 && b.length === b[3] + 4)
        pitch(b[1] * 256 + b[2]);
      // Hear each actual heap report from the three-shell stress take.
      if (/^slot\s+\d+\s+1000/m.test(s)) LabSound.note([60, 64, 67][p], 72, 0.6);
      if (s.includes("My Lua heap") && LabSound.enabled && !stat(3)) audition();
    }
    for (const p of requested) {
      if (stat(20 + p) === 2) continue;
      const peak = stat(70 + p);
      if (peak)
        append(
          p,
          peak < 0 ? "Run failed\n" : "Run finished · peak " + size(peak) + " · released\n",
          "muted",
        );
      requested.delete(p);
    }
  }
  function updatePort() {
    mode = stat(20 + port);
    const binary = stat(40 + port);
    $("shell").textContent = binary ? "Use as console" : mode === 1 ? "Exit Lua" : "Open Lua";
    $("shell").disabled = mode > 1;
    $("prompt").textContent = binary ? "RX hex >" : mode === 1 ? "Lua >" : "miniMIDI >";
    $("command").placeholder = binary
      ? "Inject bytes, e.g. 41 00 ff"
      : mode === 1
        ? "Enter Lua or ?expression"
        : "Enter a command or type help";
    $("portStatus").textContent = binary
      ? "Binary UART"
      : modes[mode] + (stat(50 + port) ? " · " + stat(50 + port) + " B dropped" : "");
    $("shortcuts").hidden = !!binary;
    $("runHint").textContent = "Ctrl + Enter  ·  " + names[port];
    $("run").disabled = !!binary;
    for (let i = 0; i < 3; i++) {
      let curr = stat(20 + i);
      $("ports").children[i].classList.toggle("active", !!curr);
      if (prevMode[i] === 1 && curr !== 1) {
        history[i] = [];
        index[i] = 0;
        inputs[i] = "";
      }
      prevMode[i] = curr;
    }
  }
  function choose(p) {
    inputs[port] = $("command").value;
    port = p;
    $("command").value = inputs[p];
    for (let i = 0; i < 3; i++) $("ports").children[i].classList.toggle("selected", p === i);
    $("ports").children[p].classList.remove("unread");
    showLog();
    updatePort();
  }
  for (let p = 0; p < 3; p++) {
    append(p, names[p] + " connected · simulated transport\n", "muted");
    append(p, "Native console ready. Type help for commands.\n");
    $("ports").children[p].onclick = () => choose(p);
  }
  for (let e of $("ports").children) e.classList.remove("unread");
  append(0, "\nRun a script on the left or open a Lua shell.\n", "input");
  function execute(cmd) {
    if (!cmd.trim()) return;
    if (stat(40 + port)) {
      try {
        let b = hex(unhex(cmd));
        dispatch("binary", port, b);
        append(port, "RX  " + b + "\n", "input");
      } catch (e) {
        notify(e.message);
      }
    } else {
      for (let line of cmd.split(/\r?\n/)) {
        if (line.length > 32768) {
          notify("Command too long");
          break;
        }
        dispatch("cmd", port, line, 0);
        if (stat(60 + port)) m._tick(clock(), 12);
      }
      history[port].push(cmd);
      history[port] = history[port].slice(-60);
      index[port] = history[port].length;
    }
    updatePort();
  }
  $("terminalForm").onsubmit = (e) => {
    e.preventDefault();
    execute($("command").value);
    $("command").value = "";
  };
  $("command").onkeydown = (e) => {
    if (e.ctrlKey && e.key === "c" && !window.getSelection().toString()) {
      e.preventDefault();
      $("interrupt").click();
    }
    if (["ArrowUp", "ArrowDown"].includes(e.key)) {
      e.preventDefault();
      let h = history[port];
      index[port] = Math.max(0, Math.min(h.length, index[port] + (e.key === "ArrowUp" ? -1 : 1)));
      $("command").value = h[index[port]] || "";
    }
  };
  $("command").onpaste = (e) => {
    let s = e.clipboardData.getData("text");
    if (s.trim().includes("\n") && !stat(40 + port)) {
      e.preventDefault();
      execute(s);
    }
  };
  $("clear").onclick = () => {
    log[port] = "";
    showLog();
  };
  $("interrupt").onclick = () => {
    dispatch("stop", port);
    updatePort();
  };
  $("shell").onclick = () => {
    if (stat(40 + port)) {
      const c = [0, 1, 2].find((i) => !stat(40 + i));
      dispatch("cmd", c, ":uart " + (port - 1) + " console", 0);
    } else execute(stat(20 + port) === 1 ? "exit" : "lua");
    updatePort();
    $("command").focus();
  };
  document
    .querySelectorAll("[data-cmd]")
    .forEach((e) => (e.onclick = () => execute((mode === 1 ? ":" : "") + e.dataset.cmd)));
  function setPage(name) {
    page = name;
    document.querySelectorAll(".page").forEach((e) => (e.hidden = e.id !== name));
    document
      .querySelectorAll("[data-page]")
      .forEach((e) => e.classList.toggle("selected", e.dataset.page === name));
    if (page === "library") {
      refreshFiles();
      showBindings();
    }
    if (page === "trace") {
      lastStatus = "";
      updateTrace();
    }
    if (page === "studio") {
      colorCode();
      showLog();
      drawWave();
    }
  }
  document.querySelectorAll("[data-page]").forEach((e) => (e.onclick = () => setPage(e.dataset.page)));
  function openCode(path) {
    let data = engine.read(path);
    if (!data) return notify("Missing source.");
    currentFile = path;
    let select = $("example");
    if (![...select.options].some((e) => e.value === path))
      select.add(new Option(path.split("/").pop(), path));
    select.value = path;
    $("code").value = text.decode(data);
    $("code").scrollTop = $("code").scrollLeft = 0;
    colorCode();
  }
  for (let name of ["orbit", "glass", "sweep", "tuning", "packet", "wire", "probe", "chaos", "atlas"])
    $("example").add(new Option(name + ".lua", "/flash/" + name + ".lua"));
  $("example").onchange = () => openCode($("example").value);
  openCode("/flash/orbit.lua");
  $("run").onclick = () => {
    let kind = Number($("mode").value);
    if (utf.encode($("code").value).length > 32768) return notify("Script exceeds 32 KiB.");
    if (kind === 2 && stat(20 + port) === 1) return notify("Choose In shell or exit Lua first.");
    dispatch("cmd", port, $("code").value, kind, currentFile.split("/").pop());
    if (currentFile === "/flash/chaos.lua" && LabSound.enabled && !stat(3) && !stat(14)) {
      // Sample the evolving table without sending test notes into the live ports.
      const source = port, session = LabSound.session;
      setTimeout(() => {
        if (session === LabSound.session && !stat(3) && stat(20 + source)) audition();
      }, 350);
    }
    updatePort();
    if (kind === 3) notify("Manage background scripts in Trace.");
  };
  $("download").onclick = () => download(currentFile.split("/").pop(), $("code").value);
  $("saveScript").onclick = () =>
    question("Save source as", currentFile.replace("/flash/", "/sd/"), (path) => {
      if (engine.put(path, utf.encode($("code").value))) {
        openCode(path);
        notify("Saved " + path);
      } else notify("Write refused. Try /sd/name.lua");
    });
  function size(v) {
    return v < 1024 ? v + " B" : (v / 1024).toFixed(1) + " KiB";
  }
  function canvas(id) {
    let c = $(id);
    let d = Math.min(window.devicePixelRatio || 1, 2),
      w = c.clientWidth,
      h = c.clientHeight;
    if (c.width !== Math.round(w * d) || c.height !== Math.round(h * d)) {
      c.width = Math.round(w * d);
      c.height = Math.round(h * d);
    }
    let g = c.getContext("2d");
    g.setTransform(d, 0, 0, d, 0, 0);
    g.clearRect(0, 0, w, h);
    for (let i = 0; i <= 16; i++) {
      g.beginPath();
      g.strokeStyle = i === 8 ? "#4a5663" : "#2a343e";
      g.lineWidth = 0.8;
      g.moveTo((i * w) / 16, 0);
      g.lineTo((i * w) / 16, h);
      if (!(i % 4)) {
        g.moveTo(0, (i * h) / 16);
        g.lineTo(w, (i * h) / 16);
      }
      g.stroke();
    }
    return { g, w, h };
  }
  function drawWave() {
    if (page !== "studio") return;
    let { g, w, h } = canvas("wave");
    let ptr = m._waveform() / 2;
    let data = viewLive ? output : m.HEAP16.subarray(ptr, ptr + 1024);
    g.beginPath();
    for (let i = 0; i < data.length; i++) {
      let x = (i * w) / (data.length - 1),
        y = h * (0.5 - 0.46 * (viewLive ? data[i] : data[i] / 32768));
      if (i === 0) g.moveTo(x, y);
      else g.lineTo(x, y);
    }
    g.strokeStyle = "#79f5c8";
    g.lineWidth = 2;
    g.shadowBlur = 7;
    g.shadowColor = "#69ffbd55";
    g.stroke();
    g.shadowBlur = 0;
    g.lineTo(w, h / 2);
    g.lineTo(0, h / 2);
    g.closePath();
    g.fillStyle = "#57efbb18";
    g.fill();
  }
  $("scopeMode").onclick = () => {
    viewLive = !viewLive;
    $("scopeTitle").textContent = viewLive ? "Live output" : "Wavetable";
    $("scopeMode").innerHTML = (viewLive ? "View table " : "View output ") + icon("swap");
    $("waveName").textContent = viewLive ? "mono" : "wave1";
    $("scaleLabel").textContent = viewLive ? "21.3 ms · 48 kHz" : "1,024 samples · signed 16-bit";
    drawWave();
  };
  function render() {
    const ptr = m._render(16) / 4;
    output.set(m.HEAPF32.subarray(ptr, ptr + 1024));
  }
  function pump() {
    while (LabSound.enabled && LabSound.queued < 0.075) {
      render();
      LabSound.pcm(output);
    }
  }
  // Audition a settings copy. Neither the live notes nor a recorded take changes.
  let preview;
  async function audition() {
    if (!LabSound.enabled) return notify("Choose Enable sound first.");
    const image = engine.info(2), session = LabSound.session;
    preview ??= MiniMidi().then(bridge);
    const copy = await preview;
    if (session !== LabSound.session || !LabSound.enabled) return;
    copy.m._reset(0);
    if (!copy.install(image)) return notify("Cannot preview these settings.");
    const clip = new Float32Array(48 * 1024);
    for (let i = 0; i < 48; i++) {
      const note = [60, 67, 72][Math.floor(i / 16)];
      if (i % 16 === 0) copy.m._midi(1, 144, note, 86);
      if (i % 16 === 11) copy.m._midi(1, 128, note, 0);
      const at = copy.m._render(16) >> 2;
      clip.set(copy.m.HEAPF32.subarray(at, at + 1024), i * 1024);
    }
    LabSound.clip(clip);
  }
  $("audition").onclick = $("previewCfg").onclick = audition;
  const held = new Set(),
    keyMap = {};
  function key(n, on) {
    if (on === held.has(n)) return;
    if (on) held.add(n);
    else held.delete(n);
    document.querySelector('[data-note="' + n + '"]')?.classList.toggle("held", on);
    dispatch("midi", 1, on ? 144 : 128, n, on ? 95 : 0);
  }
  function keyboard() {
    let white = 0;
    for (let n = 48; n <= 72; n++) {
      let black = [1, 3, 6, 8, 10].includes(n % 12);
      let name = "C C♯ D D♯ E F F♯ G G♯ A A♯ B".split(" ")[n % 12] + (Math.floor(n / 12) - 1);
      let e = document.createElement("button");
      e.dataset.note = n;
      e.title = name;
      e.setAttribute("aria-label", name);
      if (black) {
        e.className = "black";
        e.style.left = (white * 100) / 15 + "%";
      } else {
        if (white >= 7) {
          let c = "ASDFGHJK"[white - 7];
          e.textContent = c;
          keyMap[c] = n;
        } else if (n === 48) e.textContent = "C3";
        white++;
      }
      e.onpointerdown = (ev) => {
        e.setPointerCapture(ev.pointerId);
        key(n, true);
      };
      e.onlostpointercapture = () => key(n, false);
      e.onclick = (ev) => {
        if (ev.detail === 0) {
          key(n, true);
          setTimeout(() => key(n, false), 240);
        }
      };
      $("keys").append(e);
    }
  }
  keyboard();
  window.addEventListener("keydown", (e) => {
    if (
      page !== "studio" ||
      e.repeat ||
      e.metaKey ||
      e.ctrlKey ||
      e.altKey ||
      $("modal").open ||
      /INPUT|TEXTAREA|SELECT/.test(e.target.tagName)
    )
      return;
    let n = keyMap[e.key.toUpperCase()];
    if (n) key(n, true);
  });
  window.addEventListener("keyup", (e) => {
    let n = keyMap[e.key.toUpperCase()];
    if (n && held.has(n)) key(n, false);
  });
  window.addEventListener("blur", () => {
    for (const n of held) key(n, false);
  });
  $("panic").onclick = () => {
    for (let n of held) key(n, false);
    LabSound.stop();
    dispatch("stop", -1);
    notify("Notes and pattern stopped");
  };
  $("patch").onchange = () => {
    dispatch("param", "patch", $("patch").selectedIndex);
    syncParams();
  };
  $("gain").oninput = () => {
    dispatch("param", "gain", +$("gain").value);
    syncParams();
  };
  $("amount").oninput = () => {
    dispatch("param", amountSettings[$("patch").value][1], +$("amount").value);
    syncParams();
  };
  function syncParams() {
    let patch = text.decode(engine.info(3));
    $("patch").value = patch;
    let [name, k, min, max, step] = amountSettings[patch];
    let x = stat(k === "bpm" ? 15 : 9);
    $("parameterLabel").textContent = name;
    $("parameterValue").textContent = step === 1 ? Math.round(x) : x.toFixed(2);
    Object.assign($("amount"), { min, max, step, value: x });
    $("gain").value = stat(8);
    $("gainValue").textContent = Math.round(100 * stat(8)) + "%";
    $("pattern").textContent = stat(14)
      ? stat(14) + " steps · " + Math.round(stat(15)) + " BPM" + (LabSound.preferred ? "" : " · Muted")
      : LabSound.preferred ? "Play a note" : "Muted";
  }

  function saveEvents() {
    $("events").value = "[\n" + events.map((e) => "  " + JSON.stringify(e)).join(",\n") + "\n]";
  }
  function chart() {
    if (page !== "trace") return;
    let { g, w, h } = canvas("chart");
    if (!samples.length) return;
    let max = Math.max(1024, ...samples.map((v) => v[1])),
      span = Math.max(100, samples.at(-1)[0]);
    g.beginPath();
    g.strokeStyle = "#c4acff";
    g.lineWidth = 2;
    for (let [ms, b] of samples) g.lineTo((ms * w) / span, h - 3 - ((h - 23) * b) / max);
    g.stroke();
    g.font = "12px monospace";
    g.fillStyle = "#c4acff";
    g.fillText("Peak  " + size(max), 8, 12);
    g.fillStyle = "#abb4c6";
    g.fillText(span + " ms", Math.max(0, w - 85), 12);
  }
  function updateTrace() {
    if (page !== "trace") return;
    let s = text.decode(engine.info(0));
    $("stats").textContent = s;
    const ids = Array.from({ length: 6 }, (_, i) => i).filter((i) => stat(20 + i));
    const signature = ids.map((i) => i + ":" + stat(20 + i)).join();
    if (lastStatus !== signature || !ids.length) {
      lastStatus = signature;
      $("jobs").replaceChildren();
      for (let i of ids) {
        let e = document.createElement("div");
        e.textContent = "#" + i + " · " + (names[i] || "Background") + " · " + modes[stat(20 + i)];
        e.append(
          button("Stop", () => {
            dispatch("stop", i);
            updateTrace();
          }),
        );
        $("jobs").append(e);
      }
    }
    chart();
  }
  function record(on) {
    if (on) {
      if (playing) return;
      if (Array.from({ length: 6 }, (_, i) => stat(20 + i)).some(Boolean))
        return notify("Close open shells and jobs for a clean take.");
      base = engine.info(2);
      events = [];
      origin = clock();
      samples = [[0, stat(0)]];
    } else saveEvents();
    recording = on;
    $("record").textContent = on ? "Finish recording" : "Record";
    $("traceStatus").textContent = on
      ? "Recording · switch to Studio and play."
      : events.length + " events captured.";
    $("events").disabled = on;
    $("replay").disabled = on;
    $("stress").disabled = $("atlas").disabled = on;
  }
  $("record").onclick = () => record(!recording);
  function checkEvents(v) {
    if (!Array.isArray(v) || v.length > 2000) throw Error("Invalid event list");
    for (let e of v) {
      if (!Array.isArray(e) || !Number.isInteger(e[0]) || e[0] < 0 || e[0] > 3600000)
        throw Error("Invalid timestamp");
      let [, type, a, b, c, label] = e;
      const portOk = Number.isInteger(a) && a >= 0 && a < 3;
      if (
        type === "cmd" &&
        portOk &&
        typeof b === "string" &&
        utf.encode(b).length <= 32768 &&
        [0, 1, 2, 3].includes(c)
      )
        continue;
      if (type === "stop" && Number.isInteger(a) && a >= -1 && a <= 5) continue;
      if (
        type === "midi" &&
        e.length === 6 &&
        e.slice(2).every((n) => Number.isInteger(n) && n >= 0 && n <= 255)
      )
        continue;
      if (type === "param" && typeof a === "string" && a.length < 64 && Number.isFinite(b)) continue;
      if (type === "binary" && portOk && typeof b === "string" && unhex(b).length <= 16384) continue;
      throw Error("Invalid event");
    }
    return v;
  }
  function replay() {
    try {
      if (!base) throw Error("Record a take first");
      events = checkEvents(JSON.parse($("events").value));
      if (!events.length) throw Error("No events");
      requested.clear();
      LabSound.stop();
      m._reset(0);
      if (!engine.install(base)) throw Error("Invalid initial settings");
      playStart = clock();
      queue = events.slice().sort((a, b) => a[0] - b[0]);
      samples = [[0, stat(0)]];
      playing = true;
      $("traceStatus").textContent = "Playing back…";
      $("record").disabled = $("atlas").disabled = $("stress").disabled = true;
      $("replay").textContent = "Stop replay";
    } catch (e) {
      notify(e.message);
    }
  }
  function finishReplay() {
    playing = false;
    $("record").disabled = $("atlas").disabled = $("stress").disabled = false;
    $("replay").textContent = "Replay";
    $("traceStatus").textContent =
      "Replay stopped · heap " + size(stat(0)) + " · " + stat(5) + " errors";
  }
  $("replay").onclick = () => (playing ? finishReplay() : replay());
  $("atlas").onclick = () => {
    if (playing || recording) return;
    base = engine.info(2);
    // A normal editable take. Every command uses the same path as the console.
    events = [
      [0, "cmd", 0, "run /flash/atlas.lua", 0],
      [650, "cmd", 0, "lua", 0],
      [850, "cmd", 0, 'x=0.72; mm.dsp.set("feedback",x)', 0],
      [1250, "cmd", 1, "lua", 0],
      [1500, "cmd", 1, 'x=0.23; mm.dsp.set("blend",x)', 0],
      [1900, "cmd", 2, "lua", 0],
      [2400, "cmd", 2, 'x=480; mm.dsp.patch("lowpass"); mm.dsp.set("cutoff",x)', 0],
      [3000, "cmd", 0, '?x, mm.dsp.get("cutoff")', 0],
      [3600, "cmd", 1, 'mm.dsp.set("cutoff",2800)', 0],
      [4200, "cmd", 2, 'mm.dsp.set("cutoff",5400)', 0],
      [4800, "cmd", 0, 'mm.dsp.patch("echo"); mm.dsp.set("feedback",x)', 0],
      [5350, "cmd", 1, 'mm.dsp.set("blend",x)', 0],
      [5800, "cmd", 2, "exit", 0],
      [6300, "cmd", 1, "exit", 0],
      [6800, "cmd", 0, "exit", 0],
      [7200, "midi", 1, 176, 1, 104],
      [7900, "cmd", 0, "status", 0],
    ];
    saveEvents();
    replay();
  };
  $("stress").onclick = () => {
    if (playing) return;
    base = engine.info(2);
    events = [];
    for (let p = 0; p < 3; p++) {
      events.push([p * 240, "cmd", p, "lua", 0]);
      events.push([
        p * 240 + 90,
        "cmd",
        p,
        'x = {}; for i=1,1000 do x[i]=i end; print("slot",mm.stats().id,#x)',
        0,
      ]);
    }
    events.push(
      [930, "cmd", 1, "while true do end", 0],
      [990, "cmd", 2, "?x[500]", 0],
      [1310, "stop", 1],
      [1630, "cmd", 0, "exit", 0],
      [1970, "cmd", 2, "exit", 0],
    );
    saveEvents();
    replay();
  };
  $("closeAll").onclick = () => {
    if (playing) finishReplay();
    for (let i = 0; i < 6; i++) dispatch("stop", i);
    updateTrace();
  };
  $("exportTrace").onclick = () => {
    try {
      if (!base) throw Error("Record a take first");
      download(
        "take.json",
        JSON.stringify({ settings: hex(base), events: checkEvents(JSON.parse($("events").value)) }),
      );
    } catch (e) {
      notify(e.message);
    }
  };
  $("importTrace").onclick = () =>
    pick((_, data) => {
      try {
        let obj = JSON.parse(text.decode(data)),
          e = checkEvents(obj.events);
        base = unhex(obj.settings);
        events = e;
        saveEvents();
        $("traceStatus").textContent = "Loaded. Review source before replay.";
      } catch (e) {
        notify(e.message);
      }
    });
  function fileMsg(msg) {
    $("fileStatus").textContent = msg;
  }
  function refreshFiles() {
    $("path").textContent = folder;
    $("files").replaceChildren();
    let items = engine.list(folder);
    for (let name of items) {
      let path = (folder === "/" ? "" : folder) + "/" + name;
      let row = document.createElement("div"),
        isDir = name.endsWith("/");
      row.append(
        button(name, () => {
          if (isDir) {
            folder = path.slice(0, -1);
            refreshFiles();
            return;
          }
          if (name.endsWith(".lua")) {
            openCode(path);
            setPage("studio");
            return;
          }
          let data = engine.read(path);
          fileMsg(
            name +
              " · " +
              size(data.length) +
              "\n" +
              (name.endsWith(".dsp") ? text.decode(data) : hex(data.slice(0, 128))),
          );
        }),
      );
      if (!isDir) {
        row.append(button("Export", () => download(name, engine.read(path))));
        if (name.endsWith(".mml"))
          row.append(
            button("Install", () =>
              fileMsg(
                engine.install(engine.read(path)) ? "Image installed." : "Invalid settings image.",
              ),
            ),
          );
        if (folder.startsWith("/sd"))
          row.append(
            button("Delete", () =>
              dialog(
                "Delete " + name + "?",
                document.createTextNode("Remove this file from the example provider."),
                () => {
                  fileMsg(engine.remove(path) ? "Deleted." : "Delete refused.");
                  refreshFiles();
                },
              ),
            ),
          );
      }
      $("files").append(row);
    }
    if (!items.length) $("files").textContent = "Empty folder";
  }
  $("root").onclick = () => {
    folder = "/";
    refreshFiles();
  };
  $("importLua").onclick = () =>
    pick((name, data) =>
      question("Install file as", "/sd/" + name, (path) => {
        fileMsg(engine.put(path, data) ? "Installed " + path : "Write refused");
        folder = "/sd";
        refreshFiles();
      }),
    );
  $("saveCfg").onclick = () => {
    fileMsg(engine.put("/sd/active.mml", engine.info(2)) ? "Saved /sd/active.mml" : "Write refused");
    refreshFiles();
  };
  $("loadCfg").onclick = () => {
    let b = engine.read("/sd/active.mml");
    fileMsg(b && engine.install(b) ? "Recalled settings." : "No valid saved configuration.");
  };
  $("exportCfg").onclick = () => download("instrument.mml", engine.info(2));
  $("importCfg").onclick = () =>
    pick((name, data) =>
      fileMsg(engine.install(data) ? "Installed " + name : "Image rejected. Current settings retained."),
    );
  $("boot").onclick = () => {
    dispatch("cmd", 0, ":boot", 0);
    choose(0);
    setPage("studio");
    notify("Restarted · see USB CDC");
  };
  const sig = {
    "synth.note": "key, velocity",
    "synth.wave": "2,048 bytes · signed LE16",
    "synth.pattern": "notes, bpm · -1 rests",
    "synth.delay": "samples · 0 frees",
    "synth.set": "name, value",
    "synth.get": "name",
    "dsp.patch": "optional name",
    "dsp.set": "name, value",
    "dsp.get": "name",
    "lua.compile": "format → pack / unpack / size",
    "lua.hex": "bytes",
    "lua.unhex": "hex",
    "lua.doString": "source",
    "midi.route": "cable, transpose · 0 = all",
    "midi.send": "cable, status, data1, data2",
    "uart.mode": "0 or 1, console or binary",
    "uart.write": "port, bytes",
    "uart.read": "port, count",
    "buffer.write": "name, index from zero, value",
    "buffer.read": "wave1, tuning or velocity, index",
    "config.set": "name, optional id, bytes",
    "config.get": "name, optional id",
    "config.install": "MML1 bytes",
    "fs.read": "path",
    "fs.write": "path, bytes",
    "fs.list": "folder",
    "fs.remove": "path",
    sleep: "milliseconds",
    "stdio.print": "values",
  };
  function showBindings() {
    $("bindings").replaceChildren();
    for (let name of text.decode(engine.info(1)).trim().split("\n")) {
      if (!name.includes($("filter").value.toLowerCase())) continue;
      let row = document.createElement("div"),
        desc = document.createElement("span");
      desc.textContent = sig[name.slice(3)] || "No arguments";
      row.append(
        button(name + "()", () => {
          setPage("studio");
          if (!stat(20 + port) && !stat(40 + port)) $("shell").click();
          $("command").value = name + "()";
          $("command").focus();
          $("command").setSelectionRange(name.length + 1, name.length + 1);
        }),
        desc,
      );
      $("bindings").append(row);
    }
  }
  $("filter").oninput = showBindings;
  let prev = 0,
    lastDraw = 0,
    lastRender = 0;
  function loop() {
    let now = clock();
    if (playing) {
      while (queue.length && queue[0][0] <= now - playStart) {
        let [at, type, ...args] = queue.shift();
        let action =
          type === "cmd"
            ? names[args[0]] + " · " + (args[3] || args[1])
            : type === "midi"
              ? "MIDI · " + args.join(" ")
              : type;
        $("traceStatus").textContent = (at / 1000).toFixed(2) + " s  " + action.slice(0, 100);
        dispatch(type, ...args);
      }
    }
    m._tick(now, 8);
    readOutput();
    if (LabSound.enabled) pump();
    else if (now - lastRender >= 21) {
      lastRender = now;
      render();
    }
    if ((recording || playing) && now - prev >= 30) {
      prev = now;
      if (samples.length < 16000) samples.push([now - (recording ? origin : playStart), stat(0)]);
    }
    if (playing && !queue.length && now - playStart >= events.at(-1)[0] + 160) finishReplay();
    if (now - lastDraw < 70) return;
    lastDraw = now;
    let used = stat(0);
    $("state").textContent = (recording ? "Recording · " : "") + (used ? "Lua active" : "Lua dormant");
    $("lamp").classList.toggle("busy", used > 0 || recording);
    $("heap").textContent = size(used);
    $("peak").textContent = size(stat(1));
    $("voices").textContent = stat(3) + " / 8";
    updatePort();
    if (page === "studio") {
      syncParams();
      drawWave();
    } else updateTrace();
  }
  updatePort();
  syncParams();
  drawWave();
  setInterval(loop, 8);
  // Binary lab uses a second instance only while the user is experimenting.
  setupCodec();
  document.body.dataset.ready = "true";
}
function pitch(hz) {
  if (hz >= 20 && hz <= 12000) LabSound.note(69 + 12 * Math.log2(hz / 440), 90, 0.65);
}
function setupCodec() {
  const examples = [
    [
      "le:'n'B 'flags'<1:3:4> 'notes'{'key'B 'vel'B}['n']",
      "{\n  n = 2,\n  flags = {1, 3, 7},\n  notes = {\n    {key=60, vel=92},\n    {key=67, vel=88}\n  }\n}",
      "02 77 3c 5c 43 58",
    ],
    ["be:'id'B 'pitch'H 'label'p", "{id=165, pitch=442, label='lead'}", "a5 01 ba 04 6c 65 61 64"],
    ["le:'gain'f", "{gain=0.5}", "00 00 00 3f"],
  ];
  const update = () => {
    let h = $("hex").value.replace(/\s+/g, "");
    $("byteGrid").replaceChildren();
    $("byteCount").textContent = Math.floor(h.length / 2) + " bytes";
    for (let i = 0; i < Math.min(96, h.length / 2); i++) {
      const e = button(h.slice(2 * i, 2 * i + 2), () => {
        $("offset").value = i + 1;
        update();
      });
      e.title = "Byte " + (i + 1);
      e.classList.toggle("selected", i + 1 === +$("offset").value);
      $("byteGrid").append(e);
    }
  };
  $("codecDemo").onchange = () => {
    let e = examples[$("codecDemo").selectedIndex];
    $("schema").value = e[0];
    $("values").value = e[1];
    $("hex").value = e[2];
    $("readSchema").value = "";
    $("offset").value = 1;
    $("decoded").textContent = "Select Unpack to read these bytes.";
    update();
  };
  $("codecDemo").onchange();
  $("hex").oninput = update;
  $("offset").oninput = update;
  const dump =
    "local function dump(t, level)\n" +
    " if type(t)=='string' then return string.format('%q',t) end\n" +
    " if type(t)~='table' then return tostring(t) end\n" +
    " local s,keys,seen={}, {}, {}\n" +
    " for k,v in pairs(t) do if type(k)=='string' and k~='__size' then keys[#keys+1]=k; if v==v then seen[v]=true end end end\n" +
    " table.sort(keys); local names=#keys; for i,v in ipairs(t) do if names==0 or not seen[v] then keys[#keys+1]=i end end\n" +
    " for _,k in ipairs(keys) do s[#s+1]=string.rep('  ',level+1)..tostring(k)..' = '..dump(t[k],level+1) end\n" +
    " return '{\\n'..table.concat(s,',\\n')..'\\n'..string.rep('  ',level)..'}' end\n";
  function hearPacket(schema, offset) {
    if (!LabSound.enabled) return;
    const bytes = unhex($("hex").value).slice(offset);
    const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.length);
    if (schema === examples[0][0]) {
      for (let i = 0; i < Math.min(bytes[0], 16); i++)
        LabSound.note(bytes[2 + 2 * i], bytes[3 + 2 * i], 0.5, i * 0.12);
    } else if (schema === examples[1][0]) pitch(view.getUint16(1));
    else if (schema === examples[2][0])
      LabSound.note(60, Math.min(1, view.getFloat32(0, true)) * 100, 0.6);
    else
      bytes.slice(0, 12).forEach((b, i) => LabSound.note(48 + b % 24, 65, 0.22, i * 0.095));
  }
  let codec;
  async function convert(op) {
    try {
      const session = LabSound.session;
      if (!codec) codec = await MiniMidi().then(bridge);
      codec.m._reset(1);
      const quote = (s) =>
        '"' +
        hex(utf.encode(s))
          .split(" ")
          .filter(Boolean)
          .map((x) => "\\x" + x)
          .join("") +
        '"';
      let index = +$("offset").value;
      if (!Number.isInteger(index) || index < 1) throw Error("Offset must be a positive integer");
      let code =
        "local fmt=mm.lua.compile(" +
        quote((op === "read" && $("readSchema").value) || $("schema").value) +
        ")\n";
      if (op !== "pack") code += 'local raw=mm.lua.unhex("' + hex(unhex($("hex").value)) + '")\n';
      if (op === "read")
        code +=
          dump +
          "local t,n=fmt:unpack(raw," +
          index +
          ');print(dump(t,0));print("Bytes",t.__size,"Next",n)';
      else
        code +=
          "local values=" +
          $("values").value +
          "\nlocal s,n=fmt:pack(values" +
          (op === "patch" ? ",raw," + index : "") +
          ');print("HEX"..mm.lua.hex(s))';
      if (utf.encode(code).length > 32768) throw Error("Source exceeds the lab limit of 32 KiB");
      codec.call(0, code, 2);
      for (let i = 0; i < 100 && codec.m._tick(i, 80); i++) {}
      let output = text.decode(codec.pull(0));
      if (codec.stat(5) || codec.stat(50) || codec.stat(60))
        throw Error(output.slice(0, 500) || "Output or execution limit");
      if (op === "read") $("decoded").textContent = output;
      else {
        if (!output.startsWith("HEX")) throw Error("Expected a Lua table.");
        $("hex").value = hex(unhex(output.slice(3)));
        if (op === "pack") $("offset").value = 1;
        update();
        $("decoded").textContent = "Packed. Select a byte to change the read offset.";
      }
      if (session === LabSound.session) hearPacket((op === "read" && $("readSchema").value) || $("schema").value,
        op === "pack" ? 0 : index - 1);
    } catch (e) {
      $("decoded").textContent = e.message;
    }
  }
  $("pack").onclick = () => convert("pack");
  $("overwrite").onclick = () => convert("patch");
  $("unpack").onclick = () => convert("read");
  $("rawDownload").onclick = () => {
    try {
      download("record.bin", unhex($("hex").value));
    } catch (e) {
      notify(e.message);
    }
  };
  $("rawImport").onclick = () =>
    pick((name, data) => {
      $("hex").value = hex(data);
      update();
    });
}
bootStudio().catch((e) => {
  console.error(e);
  $("state").textContent = "Could not start engine";
  notify(e.message);
});
