"use strict";
const $ = (id) => document.getElementById(id);
const $$ = (sel) => [...document.querySelectorAll(sel)];
const escapeHtml = (s) =>
  String(s).replace(
    /[&<>"']/g,
    (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c],
  );
const sequence = (n, fn) => Array.from({ length: n }, (_, i) => fn(i)).join("");
const hex = (n) => n.toString(16).padStart(2, "0").toUpperCase();
const number = (n) => n.toLocaleString("en-US");
const tableRow = (...fields) =>
  "<tr>" + fields.map((v) => "<td>" + escapeHtml(v) + "</td>").join("") + "</tr>";
const initial = [
  "miniMIDI USB Lab",
  "mM_MIDI 1",
  "mM_MIDI 2",
  "mM_LEDS",
  "mM_SYNTH",
  "mM_MIDI 5",
  "mM_MIDI 6",
];
let page = "designer",
  model,
  profile,
  ports = 4,
  channels = 4,
  board = null,
  telemetry = null,
  locked = false;

function showError(message) {
  $("error").textContent = message;
  $("error").hidden = !message;
  if (message) $("error").scrollIntoView({ block: "nearest" });
}
let hub;
const reports = ["concert", "roles", "hub", "weact", "timing", "sessions", "solo"];
function view(id) {
  if (id === "solo" && !$("solo-module")) {
    const script = document.createElement("script");
    script.id = "solo-module";
    script.src = "solo.js";
    script.onerror = () => showError("Could not load Solo. Reload the page to retry.");
    document.head.append(script);
  }
  if (page === "hub" && id !== page) hub?.stop();
  if (page === "bench" && id !== page) studio.stop();
  if (page === "concert" && id !== page) concert.stop();
  if (reports.includes(id) || reports.includes(location.hash.slice(1))) {
    const hash = reports.includes(id) ? "#" + id : "";
    history.replaceState(null, "", location.pathname + location.search + hash);
  }
  for (const name of reports) {
    $(name + "-view").hidden = id !== name;
    document.body.classList.toggle("in-" + name, id === name);
  }
  page = id;
  music.view(id);
  for (const name of ["designer", "bench", "results"]) $(name).hidden = name !== id;
  $$("[data-page]").forEach((b) => b.setAttribute("aria-pressed", b.dataset.page === id));
  if (page === "results") {
    loadResults();
    studio.results();
  }
  showError("");
}
$$("[data-page],[data-go]").forEach((b) => (b.onclick = () => view(b.dataset.page || b.dataset.go)));

function diagram() {
  if (!profile) return;
  const w = Math.max(230, Math.round($("map").clientWidth));
  const small = w < 450,
    h = small ? 272 : 282,
    center = w / 2;
  const width = small ? 62 : 86,
    x = center - width / 2,
    y = (h - 194) / 2;
  const mint = "#72d8c0",
    lime = "#cafa7a",
    fog = "#bed3ca",
    muted = "#507068",
    gold = "#e8c584",
    bg = "#102b28";
  function path(d, c, stroke = 1) {
    return (
      '<path d="' +
      d +
      '" stroke="' +
      c +
      '" stroke-linecap="round" stroke-linejoin="round" stroke-width="' +
      stroke +
      '" fill="none"/>'
    );
  }
  function rect(x, y, width, height, r, color, outline = "none") {
    return (
      '<rect x="' +
      x +
      '" y="' +
      y +
      '" width="' +
      width +
      '" height="' +
      height +
      '" rx="' +
      r +
      '" fill="' +
      color +
      '" stroke="' +
      outline +
      '"/>'
    );
  }
  function dot(x, y, r, color) {
    return '<circle cx="' + x + '" cy="' + y + '" r="' + r + '" fill="' + color + '"/>';
  }
  function txt(x, y, s, c, sz = 12, anchor = "start") {
    return (
      '<text x="' +
      x +
      '" y="' +
      y +
      '" font-size="' +
      sz +
      '" fill="' +
      c +
      '" text-anchor="' +
      anchor +
      '" font-family="var(--mono)">' +
      escapeHtml(s) +
      "</text>"
    );
  }
  function waveform(x, y, len, i, c) {
    return path(
      sequence(
        90,
        (j) =>
          (j ? "L" : "M") +
          (x + (j * len) / 89) +
          " " +
          (y + 5 * Math.sin((j / 89) * Math.PI * 2 * (2 + i))),
      ),
      c,
      1.7,
    );
  }
  let image = "";
  for (let direction = 0; direction < 2; direction++) {
    const color = direction ? mint : lime,
      top = direction ? 152 : 13;
    image += txt(2, top + 7, direction ? "CAPTURE" : "PLAYBACK", color, small ? 11 : 12);
    if (!small) image += txt(2, top + 24, direction ? "Pico to computer" : "Computer to Pico", fog, 11);
    for (let i = 0; i < channels; i++) {
      const row = top + (small ? 22 : 34) + ((i + 0.5) * (small ? 80 : 74)) / channels;
      const end = y + 25 + direction * 95 + (i * 67) / Math.max(3, channels - 1);
      const left = small ? 16 : 27,
        right = x * 0.69;
      image += txt(2, row + 4, String(i + 1), fog, 11);
      image += waveform(left, row, right - left, i, color);
      image += path(
        "M" + right + " " + row + "H" + (right + 6) + "L" + (x - 10) + " " + end + "H" + (x + 6),
        muted,
      );
      const tip = direction ? right + 3 : right + 7;
      image += path(
        "M" + tip + " " + (row - 3) + "l" + (direction ? -4 : 4) + " 3 " + (direction ? 4 : -4) + " 3",
        color,
        1.4,
      );
    }
  }
  const labelX = w - x + (small ? 15 : Math.min(70, x * 0.28));
  image += txt(labelX, 20, small ? "MIDI 1.0" : "MIDI 1.0  ↔", gold, small ? 11 : 12);
  for (let i = 0; i < ports + 2; i++) {
    const row = i < ports ? 44 + i * Math.min(32, 132 / Math.max(1, ports - 1)) : 207 + (i - ports) * 32;
    const lineY = y + 25 + i * (140 / (ports + 1));
    const color = i < ports ? gold : fog;
    const s =
      i < ports
        ? profile.strings[9 + i]
        : i === ports
          ? small
            ? "CDC"
            : "CDC  ·  Serial"
          : small
            ? "MSC"
            : "MSC  ·  Disk";
    const limit = Math.max(5, Math.floor((w - labelX) / 7.6));
    const display = s.length > limit ? s.slice(0, limit - 1) + "…" : s;
    image += path(
      "M" + (w - x - 6) + " " + lineY + "h10L" + (labelX - 9) + " " + row + "H" + (labelX - 4),
      muted,
    );
    image += dot(labelX - 6, row, 2.4, color);
    image += txt(labelX, row + 4, display, i < ports ? "#f8f6e8" : fog, small ? 11 : 12);
  }
  const boardX = x - 1,
    boardW = width + 2;
  image += rect(boardX, y, boardW, 194, 5, "#1c5d4b", "#669b7a");
  for (let j = 0; j < 2; j++) {
    const xx = j ? w - x - 4 : x + 4;
    for (let i = 0; i < 20; i++) {
      const yy = y + 7 + i * 9.45;
      image += rect(xx - 3, yy - 2.9, 6, 5.8, 1, "#e7d4a0") + dot(xx, yy, 1.65, bg);
    }
    image += dot(j ? w - x - 13 : x + 13, y + 11, 4, bg) + dot(j ? w - x - 13 : x + 13, y + 183, 4, bg);
  }
  image +=
    rect(center - 12, y - 8, 24, 24, 2, "#b5ccc1") + rect(center - 10, y - 7, 20, 5, 1, "#405e55");
  for (let i = -1; i < 2; i++)
    image += path("M" + (center + i * 6) + " " + (y + 17) + "v17l" + 6 * i + " 16v26", "#6aa88c");
  image +=
    rect(center - 9, y + 33, 18, 14, 2, "#d4d7c6") +
    dot(center, y + 40, 5, "#698076") +
    dot(center + 16, y + 25, 2.8, lime);
  image +=
    rect(center - 15, y + 76, 30, 30, 2, "#102d27", "#6aa88c") +
    dot(center - 11, y + 80, 1.5, "#bbd2c8");
  for (let i = -2; i < 3; i++)
    image += path("M" + (center + 4 * i) + " " + (y + 107) + "v14l" + i * 3 + " 13v13", "#68a187");
  image += rect(center - 8, y + 125, 16, 19, 1, bg);
  image += txt(center, y + 166, "RP2040", "#e7f2ce", small ? 9 : 11, "middle");
  image += sequence(3, (i) => dot(center + (i - 1) * 7, y + 181, 2.2, gold));
  image += txt(center, h - 6, "48 kHz  ·  PCM16", fog, 11, "middle");
  $("map").innerHTML =
    '<svg role="img" aria-label="' +
    channels +
    " capture and playback channels, " +
    ports +
    ' bidirectional MIDI ports, CDC and MSC" viewBox="0 0 ' +
    w +
    " " +
    h +
    '">' +
    image +
    "</svg>";
}
new ResizeObserver(diagram).observe($("map"));

$("cables").innerHTML = sequence(
  6,
  (i) =>
    "<label><span>0" +
    (i + 1) +
    '</span><input id="cable' +
    i +
    '" aria-label="MIDI cable ' +
    (i + 1) +
    '" maxlength="31" autocomplete="off"></label>',
);
const inputs = [$("name"), ...$$("#cables input")];
inputs.forEach((input) => (input.oninput = render));
$$("[data-ch]").forEach(
  (b) =>
    (b.onclick = () => {
      channels = Number(b.dataset.ch);
      render();
    }),
);
$$("[data-ports]").forEach(
  (b) =>
    (b.onclick = () => {
      ports = Number(b.dataset.ports);
      render();
    }),
);
function reset() {
  showError("");
  inputs.forEach((v, i) => (v.value = initial[i]));
  ports = 4;
  channels = 4;
  render();
}
function render() {
  if (!model) return;
  inputs.slice(1).forEach((input, i) => (input.closest("label").hidden = i >= ports));
  $$("[data-ports]").forEach((b) => b.setAttribute("aria-pressed", Number(b.dataset.ports) === ports));
  profile = JSON.parse(model(channels, ports, ...inputs.map((x) => x.value)));
  const ok = !profile.errors.length;
  $("boardname").textContent = profile.strings[2] || "Unnamed device";
  $("pairs").textContent =
    channels / 2 +
    (channels === 2 ? " stereo pair" : " stereo pairs") +
    " per direction · one audio device";
  $$("[data-ch]").forEach((b) => b.setAttribute("aria-pressed", Number(b.dataset.ch) === channels));
  $("usb-number").textContent = Math.ceil(profile.periodic_ns / 1000) + " / 900 µs";
  $("ram-number").textContent = number(profile.dpram) + " / 4,096 B";
  $("usb-bar").style.width = Math.min(100, profile.periodic_ns / 9000) + "%";
  $("usb-bar").classList.toggle("hot", profile.periodic_ns > 900000);
  $("ram-bar").style.width = profile.dpram / 40.96 + "%";
  $("validity").textContent = ok ? "Valid" : "Blocked";
  $("validity").classList.toggle("warn", !ok);
  $("validation").classList.toggle("warn", !ok);
  $("validation").textContent = ok
    ? "Each direction carries " +
      profile.bytes +
      " B per ms nominally, up to " +
      profile.peak +
      " B per packet."
    : profile.errors.join(" ");
  $("export").disabled = !ok;
  $("save").disabled = !ok;
  diagram();
  inspect();
}
function inspect() {
  const raw = [...profile.device, ...profile.config];
  const functions = [
    "Capture",
    "Playback",
    "Rate feedback",
    "CDC status",
    "CDC data",
    "CDC data",
    "MIDI",
    "MIDI",
    "Storage",
    "Storage",
  ];
  $("eplist").innerHTML = profile.endpoints
    .map((e, i) =>
      tableRow(
        functions[i],
        e.interface,
        "0x" + hex(e.address) + (e.address > 127 ? " IN" : " OUT"),
        ["Control", "Isochronous", "Bulk", "Interrupt"][e.attr & 3],
        e.bytes + " B",
      ),
    )
    .join("");
  $("hex").textContent = sequence(
    Math.ceil(raw.length / 16),
    (i) =>
      (16 * i).toString(16).padStart(4, "0") +
      "    " +
      raw
        .slice(16 * i, 16 * i + 16)
        .map(hex)
        .join(" ") +
      "\n",
  );
  let compare = raw.length + " bytes · Full speed · Device + configuration";
  if (board) {
    const same = raw.length === board.bytes.length && raw.every((v, i) => v === board.bytes[i]);
    compare += same ? " · Bytes match Pico" : " · Bytes differ from Pico";
    if (board.product !== profile.strings[2]) compare += " · Different product name";
    if (
      profile.midiPorts !== board.ports.length ||
      !profile.strings.slice(9, -1).every((s, i) => board.ports[i]?.endsWith(s))
    )
      compare += " · Check MIDI port names";
  } else compare += " · Offline design";
  $("compare").textContent = compare;
}
$$("[data-format]").forEach(
  (b) =>
    (b.onclick = () => {
      $$("[data-format]").forEach((v) => {
        const active = b === v;
        v.setAttribute("aria-pressed", active);
        $(v.dataset.format).hidden = !active;
      });
    }),
);
function download(filename, data) {
  const link = document.createElement("a");
  link.download = filename;
  link.href = URL.createObjectURL(new Blob([data], { type: "text/plain" }));
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 1000);
}
$("reset").onclick = reset;
$("open").onclick = () => $("file").click();
$("file").onchange = async (event) => {
  const file = event.target.files[0];
  if (!file) return;
  event.target.value = "";
  try {
    if (file.size > 65536) throw Error();
    const saved = JSON.parse(await file.text());
    if (![2, 4, 6].includes(saved.channels) || !Array.isArray(saved.strings)) throw Error();
    const count = saved.midiPorts === undefined ? 4 : saved.midiPorts;
    if (!Number.isInteger(count) || count < 1 || count > 6 || saved.strings.length !== count + 10)
      throw Error();
    const fields = [saved.strings[2], ...saved.strings.slice(9, -1)];
    if (
      fields.length !== count + 1 ||
      !fields.every((s) => typeof s === "string" && /^[ -~]{1,31}$/.test(s))
    )
      throw Error();
    // Treat only the settings as input. Always regenerate the USB bytes in C++.
    inputs.forEach((input, i) => (input.value = fields[i] ?? initial[i]));
    channels = saved.channels;
    ports = count;
    showError("");
    render();
  } catch {
    showError("Choose a JSON profile saved by the USB lab.");
  }
};
$("export").onclick = () => download("profile.h", profile.header);
$("save").onclick = () => download("profile.json", JSON.stringify(profile, null, 2));
$("save").disabled = true;
UsbModel()
  .then((m) => {
    model = m.cwrap("profile", "string", ["number", "number", ...Array(7).fill("string")]);
    reset();
    hub = hubWorkbench(m);
  })
  .catch(() => showError("Build the WebAssembly model with make web, then reload."));

async function api(action, params = {}) {
  const reply = await fetch("/api", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ action, ...params }),
  });
  if (action === "run" && reply.ok) {
    const reader = reply.body.pipeThrough(new TextDecoderStream()).getReader();
    let buffer = "";
    while (true) {
      const { value, done } = await reader.read();
      if (done) throw Error("Test connection interrupted");
      buffer += value;
      const lines = buffer.split("\n");
      buffer = lines.pop();
      for (const line of lines) {
        const row = JSON.parse(line);
        if (row.error) throw Error(row.error);
        if (row.result) return row.result;
        displayStatus(row.pico);
        $("last").textContent =
          number(row.host.checked) +
          " frames checked · " +
          number(row.host.received) +
          " MIDI messages back";
      }
    }
  }
  const data = await reply.json();
  if (!reply.ok) throw Error(data.error || "Bench unavailable");
  return data;
}
function metrics(entries) {
  return (
    '<div class="metrics">' +
    entries
      .map(
        ([key, value]) =>
          "<span>" + escapeHtml(key) + "<strong>" + escapeHtml(value) + "</strong></span>",
      )
      .join("") +
    "</div>"
  );
}
function meters(averages, peaks) {
  return sequence(2, (i) => {
    const avg = averages[i];
    return (
      '<div class="core"><div class="between"><div>Core ' +
      i +
      (i ? " · Audio" : " · USB") +
      " &nbsp; <small>Peak " +
      peaks[i].toFixed(1) +
      "%</small></div><strong>" +
      avg.toFixed(1) +
      "% used</strong></div>" +
      '<div class="track"><i style="width:' +
      Math.min(100, avg) +
      '%"></i></div><small>' +
      Math.round(Math.max(0, 100 - avg) * 10) +
      " µs free per ms on average</small></div>"
    );
  });
}
function displayStatus(s) {
  telemetry = s;
  studio.update(s);
  $("physical").textContent = board.product;
  $("identity").textContent = board.port + " / " + s.mhz + " MHz  /  " + s.channels + " × " + s.channels;
  $("activity").textContent =
    ["Idle", "Capture", "Playback", "Full duplex"][s.streams] +
    " · " +
    board.pcm +
    " · " +
    number(s.blocks) +
    " audio blocks";
  const cpus = [s.core0, s.core1];
  $("cores").innerHTML = meters(
    cpus.map((a) => (100 * a[0]) / Math.max(a[1], 1)),
    cpus.map((a) => a[2] / 10),
  );
  $("live-stats").className = "";
  $("live-stats").innerHTML = metrics([
    ["Worst block", s.maxBlockUs + " µs"],
    ["Misses", s.miss],
    ["Under / over", s.under + " / " + s.over],
    ["MIDI drops", s.drops],
  ]);
  $("feedback").textContent =
    (s.streams & 2
      ? "Feedback " + (s.feedback / 65536).toFixed(4) + " frames/ms"
      : "Playback inactive") +
    " · " +
    s.late +
    " gaps over 1.8 ms";
  $("loop").checked = !!s.loop;
  $("echo").checked = !!s.echo;
  $$("#signals input[type=checkbox]").forEach((el, i) => (el.checked = !!(s.tones & (1 << i))));
  $("ports").innerHTML = sequence(
    s.midi.length,
    (i) =>
      '<div class="ports"><span>' +
      escapeHtml(board.ports[i] || "Cable " + (i + 1)) +
      '</span><span class="number">' +
      number(s.midi[i]) +
      " packets</span></div>",
  );
}
function linkState(info) {
  if (!info) studio.stop();
  board = info;
  $("connect").dataset.connected = String(!!info);
  $("connect").querySelector("span").textContent = info ? "Disconnect" : "Connect Pico";
  $("offline").hidden = !!info;
  $("online").hidden = !info;
  $("quiet").disabled = !info;
  if (profile) inspect();
}
async function task(fn, long = false) {
  if (locked) return;
  locked = true;
  showError("");
  if (long) {
    $("online").inert = true;
    $("connect").disabled = true;
    $("quiet").disabled = true;
  }
  try {
    await fn();
  } catch (e) {
    showError(e.message);
  } finally {
    if (long) {
      $("online").inert = false;
      $("connect").disabled = false;
      $("quiet").disabled = !board;
    }
    locked = false;
  }
}
function connect() {
  task(async () => {
    if (board) {
      studio.stop();
      try {
        await api("command", { command: "quiet" });
      } finally {
        linkState(null);
      }
      return;
    }
    const found = await api("connect");
    linkState(found.board);
    studio.setup(found.board);
    $("signals").innerHTML = sequence(
      found.status.channels,
      (i) =>
        '<div class="sig"><label class="switch">Tone ' +
        (i + 1) +
        '<input type="checkbox" data-index="' +
        i +
        '"></label><input type="number" aria-label="Channel ' +
        (i + 1) +
        ' frequency" min="20" max="20000" step="1" value="' +
        (220 + 110 * i) +
        '"><span>Hz</span></div>',
    );
    $$(".sig").forEach((row, i) => {
      const [toggle, pitch] = row.querySelectorAll("input");
      pitch.onchange = () => {
        if (!pitch.value || !pitch.reportValidity()) return;
        command("tone " + (i + 1) + " " + pitch.value);
      };
      toggle.onchange = () => {
        if (!pitch.value || !pitch.reportValidity()) {
          toggle.checked = false;
          return;
        }
        const mask = $$("#signals input[type=checkbox]").reduce(
          (m, v, j) => (v.checked ? m | (1 << j) : m),
          0,
        );
        task(async () => {
          if (toggle.checked) await api("command", { command: "tone " + (i + 1) + " " + pitch.value });
          displayStatus(await api("command", { command: "tones " + mask }));
        });
      };
    });
    $("recording").hidden = true;
    $("last").textContent = "";
    displayStatus(found.status);
    view("bench");
  });
}
function command(cmd) {
  task(async () => displayStatus(await api("command", { command: cmd })));
}
$("join").onclick = $("connect").onclick = connect;
$("quiet").onclick = () => {
  studio.stop();
  command("quiet");
};
$("arm").onclick = () => command(telemetry.engine[0] ? "engine 0" : "engine 1");
$("clear").onclick = () => command("clear");
for (const name of ["loop", "echo"])
  $(name).onchange = () => command(name + " " + Number($(name).checked));
setInterval(async () => {
  if (locked || !board || page !== "bench" || document.hidden) return;
  locked = true;
  try {
    displayStatus(await api("status"));
  } catch (e) {
    linkState(null);
    showError(e.message);
  } finally {
    locked = false;
  }
}, 1000);
$("run").onclick = () =>
  task(async () => {
    $("last").textContent = "Sending MIDI on every port and checking each returned frame…";
    try {
      const r = await api("run", { depth: Number($("depth").value), dsp: $("dsp").checked });
      $("last").textContent =
        (r.passed ? "Passed" : "Review") +
        " · " +
        (r.error ||
          number(r.host.checked) +
            " frames checked · " +
            r.host.wrong +
            " wrong · " +
            number(r.host.received) +
            " of " +
            number(r.host.sent) +
            " MIDI messages back · " +
            r.alignment_ms +
            " ms alignment · " +
            r.pico.late +
            " long callback gaps · " +
            r.pico.miss +
            " missed blocks · " +
            r.pico.under +
            " / " +
            r.pico.over +
            " under / over during test · Core 0 used " +
            r.avg[0].toFixed(1) +
            "% · Core 1 used " +
            r.avg[1].toFixed(1) +
            "%");
      displayStatus(await api("status"));
    } catch (e) {
      $("last").textContent = "Test interrupted";
      throw e;
    }
  }, true);

async function solo(i, url = "capture.wav") {
  return mmSound.clip(url, {channel:i, fresh:url === "capture.wav"});
}
$("record").onclick = () =>
  task(async () => {
    $("record").textContent = "Recording…";
    try {
      const r = await api("capture");
      $("recording").hidden = false;
      $("waves").innerHTML = r.channels
        .map((v, i) => {
          const d = v.wave
            .map((s, x) => (x ? "L" : "M") + x + " " + (31 - (s * 28) / Math.max(4096, v.peak)))
            .join("");
          return (
            '<div class="wave"><span>Input ' +
            (i + 1) +
            '<br><b class="number">' +
            (v.peak ? v.hz + " Hz" : "Silent") +
            "</b></span>" +
            '<svg viewBox="0 0 600 62" preserveAspectRatio="none" aria-label="Recorded waveform"><path d="' +
            d +
            '" stroke="#00694f" fill="none" stroke-width="1.5" vector-effect="non-scaling-stroke"/></svg><button>Solo ▶</button></div>'
          );
        })
        .join("");
      $$(".wave button").forEach(
        (b, i) => (b.onclick = () => solo(i).catch((e) => showError(e.message))),
      );
      $("recording").scrollIntoView({ block: "nearest" });
    } finally {
      $("record").textContent = "Record 2 seconds";
    }
  }, true);

async function loadResults() {
  const target = $("evidence");
  let data;
  try {
    const response = await fetch("results.json");
    if (!response.ok) return;
    data = await response.json();
  } catch {
    return;
  }
  const run = data.endurance,
    s = run.pico,
    h = run.host;
  const intact =
    run.exitCode === 0 &&
    !h.wrong &&
    !h.stale &&
    h.received === h.sent &&
    !s.bad &&
    !s.drops &&
    !s.under &&
    !s.over;
  const results = Object.entries(data.workloads)
    .map(([name, value]) =>
      tableRow(name, ...value.avg.map((v, i) => v.toFixed(2) + "% / " + value.peak[i].toFixed(1) + "%")),
    )
    .join("");
  const baseline = data.workloads["Duplex + MIDI + CDC"].avg;
  const addedTime = (v) => {
    const core = v.mode.startsWith("Core 1") ? 1 : 0;
    return Math.round(10 * (v.detail.avg[core] - baseline[core])) + " µs";
  };
  const ceilings = [...new Set(data.loads.map((v) => v.mode))]
    .map((mode) => {
      const trials = data.loads.filter((v) => v.mode === mode);
      const ok = trials.filter((v) => v.passed).at(-1);
      const first = trials.find((v) => !v.passed);
      return tableRow(
        mode,
        ok ? ok.us + " µs" : "—",
        ok ? addedTime(ok) : "—",
        first ? first.us + " µs" : "Test limit",
      );
    })
    .join("");
  const limits = data.loads
    .map((v) => tableRow(v.mode, v.us + " µs", addedTime(v), v.passed ? "Clean" : v.failure))
    .join("");
  const latencies = data.latencies
    .map((v) =>
      tableRow(
        v.depth + " ms",
        v.period + " × " + v.periods,
        v.detail.request[0] + " s",
        v.ms == null ? "—" : v.ms + " ms",
        v.passed ? "Clean" : "Review",
      ),
    )
    .join("");
  target.innerHTML =
    '<div class="columns"><div class="instrument telemetry"><div class="between"><div><p class="eyebrow">Saved measurement / ' +
    escapeHtml(run.date.slice(0, 10)) +
    "</p><h2>" +
    Math.floor(h.elapsed / 60) +
    ' minutes of duplex audio</h2></div><b class="chip' +
    (run.passed ? '">Clean' : ' warn">Review') +
    "</b></div>" +
    metrics([
      ["Frames compared", number(h.checked)],
      ["Wrong frames", number(h.wrong)],
      ["MIDI messages back", number(h.received)],
      ["Missing MIDI", number(h.sent - h.received)],
      ["Audio alignment", run.alignment_ms + " ms"],
      ["Missed blocks", number(s.miss)],
    ]) +
    "<p>" +
    (intact ? "All samples and MIDI matched. " : "Check the saved data for errors. ") +
    s.late +
    " callback gaps above 1.8 ms. Longest gap " +
    Math.max(...s.gapUs) +
    " µs.</p>" +
    '</div><div class="panel"><h2>CPU during the run</h2><p class="hint">RP2040 · ' +
    s.mhz +
    " MHz · 4 × 4 at 48 kHz</p><div>" +
    meters(run.avg, run.peak) +
    '</div><p class="hint">Core 1 includes ' +
    s.load[1] +
    " µs of synthetic DSP work per 64 frames. The longest block took " +
    s.maxBlockUs +
    " µs.</p></div></div>" +
    '<div class="panel"><div class="between"><h2>Recorded test tones</h2><a href="tones.wav" download>WAV ↓</a></div><p class="hint">Solo one channel from the actual Pico recording.</p><div class="actions solos">' +
    data.tones.channels
      .map(
        (c, i) => '<button data-solo="' + i + '">▶ ' + (i + 1) + " · " + Number(c.hz) + " Hz</button>",
      )
      .join("") +
    "</div></div>" +
    '<div class="panel"><h2>What USB costs</h2><p class="hint">Average / peak load without artificial DSP work</p><div class="scroll"><table><thead><tr><th>Workload</th><th>Core 0</th><th>Core 1</th></tr></thead><tbody>' +
    results +
    "</tbody></table></div></div>" +
    '<div class="panel"><h2>Audio alignment</h2><p class="hint">Start of matched capture relative to playback, including host buffering. Each test includes 900 µs of simulated DSP per block.</p><div class="scroll"><table><thead><tr><th>Queue target</th><th>Frames × periods</th><th>Duration</th><th>Offset</th><th>Outcome</th></tr></thead><tbody>' +
    latencies +
    "</tbody></table></div></div>" +
    '<div class="panel"><h2>Extra work before failure</h2><p class="hint">' +
    data.loads[0].detail.request[0] +
    ' seconds per step, one core at a time. Core 0 requests work per ms, core 1 per 64 frames. Extra busy time includes scheduling and interrupts. Near saturation the Pico can skip slices.</p><div class="scroll"><table><thead><tr><th>Workload</th><th>Last clean request</th><th>Extra busy time / ms</th><th>First failure</th></tr></thead><tbody>' +
    ceilings +
    '</tbody></table></div><details><summary>All load steps</summary><div class="scroll"><table><thead><tr><th>Workload</th><th>Requested</th><th>Extra busy time / ms</th><th>Outcome</th></tr></thead><tbody>' +
    limits +
    "</tbody></table></div></details></div>";
  $$("[data-solo]").forEach(
    (b) =>
      (b.onclick = () => solo(Number(b.dataset.solo), "tones.wav").catch((e) => showError(e.message))),
  );
}

// R29 replay. One record per 100 ms of A's captured return. The
// embedded data holds peak magnitude and control metadata only.
const concert = (() => {
  const b = Uint8Array.from(atob($("r29-data").textContent), (ch) => ch.charCodeAt(0));
  const trace = new DataView(b.buffer);
  const position = $("r29-position");
  const button = $("r29-play");
  const pads = $("r29-pads");
  const paths = ["", ""];
  let animation = 0;
  let start, tickMs, playingAudio = false;
  function audition() {
    stop();
    playingAudio = true;
    return mmSound.clip("audio/afterglow.mp3", {
      offset: Math.min(119, position.value / 10), duration: 6,
    });
  }
  pads.innerHTML = sequence(40, () => "<i></i>");
  for (let i = 0; i < 1200; i++) {
    const h = Math.round(trace.getUint16(i * 6, true) / 160);
    paths[trace.getUint8(i * 6 + 4) >> 4 === 1 ? 1 : 0] += "M" + i + " " + (50 - h) + "v" + 2 * h;
  }
  $("r29-normal").setAttribute("d", paths[0]);
  $("r29-edited").setAttribute("d", paths[1]);

  function draw(tick) {
    position.value = tick;
    const i = Math.max(0, tick - 1) * 6;
    const flags = trace.getUint8(i + 4);
    const pad = flags & 15;
    const phase = flags >> 4;
    const peak = trace.getUint16(i, true);
    const time = Math.floor(tick / 600) + ":" + ((tick % 600) / 10).toFixed(1).padStart(4, "0");
    const ended = tick === 1200;
    $("r29-time").textContent = time;
    position.setAttribute("aria-valuetext", time + " of two minutes");
    $("r29-count").textContent = number(tick ? trace.getUint16(i + 2, true) : 0);
    $("r29-mode").textContent = ended ? "Take complete"
      : tick < 83 ? "Boards running independently"
      : tick < 84 ? "B · Edit requested"
      : tick < 703 ? "All control bridges off"
      : tick < 707 ? "C · Rejoined"
      : "Boards running independently";
    $("r29-fx").textContent = ["Velvet", "Velvet · darker", "Velvet · restored"][phase]
      + "　Filter " + trace.getUint8(i + 5) + "/127";
    $("r29-level").textContent = tick && peak ? (20 * Math.log10(peak / 32768)).toFixed(1) + " dBFS peak" : "Silence";
    $("r29-led").textContent = ended ? "Clear" : "Pad " + pad;
    for (let j = 0; j < 8; j++) pads.children[32 + j].classList.toggle("lit", !ended && j === pad);
    for (const jump of $$(".r29-jumps button")) {
      jump.setAttribute("aria-pressed", Number(jump.dataset.tick) === tick);
    }
  }
  function stop() {
    cancelAnimationFrame(animation);
    animation = 0;
    if (playingAudio) mmSound.stop();
    playingAudio = false;
    button.textContent = mmSound.enabled ? "▶ Play render · 1×" : "▶ Replay trace · 4×";
  }
  function frame(now) {
    const tick = Math.min(1200, Math.max(0, Math.round((now - start) / tickMs)));
    draw(tick);
    if (tick >= 1200) stop();
    else animation = requestAnimationFrame(frame);
  }
  button.onclick = () => {
    if (animation) return stop();
    if (+position.value === 1200) draw(0);
    tickMs = mmSound.enabled ? 100 : 25;
    start = performance.now() - position.value * tickMs;
    playingAudio = mmSound.enabled;
    if (playingAudio) mmSound.clip("audio/afterglow.mp3", {
      offset: () => (performance.now() - start) / 1000,
    });
    button.textContent = "Ⅱ Pause trace";
    animation = requestAnimationFrame(frame);
  };
  position.oninput = () => {
    stop();
    draw(+position.value);
  };
  $$(".r29-jumps button").forEach((el) => {
    el.onclick = () => {
      stop();
      draw(+el.dataset.tick);
      if (mmSound.enabled) audition();
    };
  });
  document.addEventListener("visibilitychange", () => { if (document.hidden) stop(); });
  document.addEventListener("mm-sound-change", stop);
  stop();
  draw(+position.value);
  return { stop, audition };
})();

// R50 uses the actual boot decision from roles.hpp. Regenerate with r50/selector.sh --update.
const roleCode = "AGFzbQEAAAABCAFgA39/fwF/AwIBAAUDAQACBxgCBm1lbW9yeQIAC3NlbGVjdF9yb2xlAAAKJAEiACACBEBBAA8LIABBEEYEQEEBDwtBACABQQBHQQF0IAAbCwBJD3RhcmdldF9mZWF0dXJlcwQrD211dGFibGUtZ2xvYmFscysIc2lnbi1leHQrD3JlZmVyZW5jZS10eXBlcysKbXVsdGl2YWx1ZQ==";
function roleModel() {
  const wasm = Uint8Array.from(atob(roleCode), (ch) => ch.charCodeAt(0));
  const selectRole = new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports.select_role;
  const jumpers = $$("[data-high]");
  const boot = $("r50-boot");
  let high = 16;
  function show() {
    const normal = boot.value === "normal", fault = boot.value === "fault";
    const mode = selectRole(high, normal, fault);
    const measured = mode === 1 && !normal;
    const native = ["BOOTSEL", "Device", "Host"][mode];
    const reason = fault ? "The watchdog returns to ROM even when the jumper requests host mode."
      : high === 8 ? "Mixed samples go straight to ROM. Check the jumper before the next boot."
      : "A USB launch keeps the PC in control. Choose Normal power-up to model native hosting.";
    for (const btn of jumpers) btn.setAttribute("aria-pressed", Number(btn.dataset.high) === high);
    $("r50-map").dataset.mode = mode;
    $("r50-native").textContent = native;
    $("r50-left").textContent = ["ROM recovery", "MIDI · Audio · Serial · Drive", "External hub · PC detached"][mode];
    $("r50-pio").textContent = mode === 1 ? "Host" : "Parked";
    $("r50-right").textContent = measured ? "Timer running · No hub" : mode === 1 ? "Powered hub pending" : "No PIO traffic requested";
    $("r50-read").textContent = fault ? "Watchdog override" : high + " / 16 high";
    $("r50-shunt").style.opacity = high === 0 ? 1 : high === 8 ? 0.45 : 0;
    $("r50-mode").textContent = measured ? "Tested on USB" : mode === 0 ? "Recovery model" : "Fixture pending";
    $("r50-explain").textContent = measured ? "The PC saw all four functions. The PIO host ran with no downstream devices."
      : mode === 0 ? reason : mode === 2 ? "The grounded jumper requests host mode. USB-C and hub power still need physical checks."
      : "The default requests a PIO host alongside the PC connection. Hub power-up and APC tests are pending.";
  }
  for (const btn of jumpers) btn.onclick = () => {
    high = Number(btn.dataset.high);
    show();
    music.roles();
  };
  boot.onchange = () => { show(); music.roles(); };
  show();
}
function reportRoute() {
  const target = location.hash.slice(1);
  if (reports.includes(target)) view(target);
  else if (reports.includes(page)) view("designer");
}
window.addEventListener("hashchange", reportRoute);
reportRoute();
music.view(page);
try {
  roleModel();
} catch {
  $("r50-mode").textContent = "Static view";
  $("r50-explain").textContent = "Enable WebAssembly to try the firmware selector. The measurements below are available offline.";
  $$(".r50-controls button, .r50-controls select").forEach((el) => (el.disabled = true));
}

// R79 · All inventory, admission, clock and completion state comes from C++.
function hubWorkbench(module) {
  const stopReplay = measured102(module, stop);
  const stopSong = measured112(stop);
  bridgeWorkbench(module, stop);
  rimWorkbench(stop);
  const request = module.cwrap("hubRun", "string", ["string", "number", "number", "number", "string"]);
  const rehearse = module.cwrap("r96Replay", "string", ["number"]);
  for (const [mode, id] of ["r96-pull", "r96-flood"].entries()) {
    const button = $(id);
    button.disabled = false;
    button.onclick = () => {
      stop();
      const run = JSON.parse(rehearse(mode));
      const notes = $("r96-notes");
      notes.replaceChildren();
      if (!run.notes || run.old === run.fresh || run.retired !== 1 || run.apcRx || run.streams) {
        $("r96-result").textContent = "The simulator could not isolate the new session.";
        return;
      }
      const names = ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"];
      for (const midi of run.notes) {
        const key = document.createElement("b");
        key.textContent = names[midi % 12] + (Math.floor(midi / 12) - 1);
        notes.append(key);
      }
      $("r96-result").textContent =
        (run.drops ? "Queue full. A missed key release ended the old session." : "Reconnected. The old session ended.") +
        ` Blocked ${run.stale} stale ${run.stale === 1 ? "note" : "notes"}. Repainted ${run.repaint}/55 lamps after ${run.busy} retry.`;
      mmSound.score(run.notes.map((key, i) => [key, [0, 0.30, 0.45, 0.60][i], i ? 0.11 : 0.12, 0.08, "triangle"]));
    };
  }
  const scenes = [
    "Four devices discovered. Select a socket to open a stream or plug in different gear.",
    "Five streams active. Start the clock, then unplug the headset. Watch Studio keep counting.",
    "Headset reconnected. Its old transfer was rejected. Studio kept all 36,000 frames.",
    "Two identical adapters returned in reverse order. Only the explicitly reopened input resumed.",
    "The mic needs 208 B/ms. Only 168 remain. Close one Studio audio stream and try the mic again.",
    "Six devices fit. Unplug one, then retry the DIN adapter on the last socket.",
  ];
  const paths = [
    '<path d="M5 22v-5a11 11 0 0 1 22 0v5M5 18h5v9H7a2 2 0 0 1-2-2zm22 0h-5v9h3a2 2 0 0 0 2-2z"/>',
    '<rect x="3" y="6" width="26" height="20" rx="4"/><path d="M6 17h4l3-6 5 10 3-6h5"/>',
    '<rect x="2" y="6" width="28" height="20" rx="2"/><path d="M3 16h26M8 16v9m5-9v9m6-9v9m5-9v9M7 11h1m4 0h1m4 0h1m4 0h1"/>',
    '<rect x="8" y="12" width="16" height="17" rx="3"/><path d="M11 12V3h10v9M14 7v1m4-1v1m-4 16h4"/>',
    '<circle cx="16" cy="16" r="13"/><path d="M8 16h.3M10 11h.3M16 8h.3M22 11h.3M24 16h.3M14 24h4"/>',
    '<rect x="2" y="6" width="28" height="9" rx="2"/><rect x="2" y="17" width="28" height="9" rx="2"/><path d="M7 10h4m-4 11h4m11-11h2m-2 11h2"/>',
    '<rect x="3" y="5" width="26" height="22" rx="4"/><path d="M10 16h12m-6-6v12"/>',
  ];
  const icon = (id) => '<svg aria-hidden="true" viewBox="0 0 32 32" width="32" height="32" fill="none" stroke="currentColor" stroke-width="2.1" stroke-linecap="round" stroke-linejoin="round">' + (paths[id] || paths[6]) + "</svg>";
  const portName = (n) => n > 255 ? (n >> 8) + "." + (n & 255) : String(n);
  const deviceName = (p) => state.fixtures[p.fixture]?.name ?? (p.epoch ? "Imported USB" : "Plug in");
  const unit = (o) => o.kind === "Storage" ? "reads" : o.kind === "APC panel" ? "pad events" : o.hz ? "frames" : "messages";
  const jack = (o) => o.kind + (o.kind.startsWith("MIDI") ? " · " + (o.cable + 1) : "");
  const usbId = (v) => hex(v).padStart(4, "0");
  let state, selected = 0, timer = null, trace = [];

  function activity(p) {
    const source = p.options?.find(o => o.lease && o.hz) ?? p.options?.find(o => o.lease);
    return source ? number(source.units) + " " + unit(source) : "";
  }
  function tree() {
    function jackCard(p, i) {
      const open = p.options?.filter((o) => o.lease).length || 0;
      const title = deviceName(p);
      const text = open ? open + " active" : p.epoch ? p.options.length + " options" : "Empty";
      return `<button data-socket="${i}" aria-pressed="${selected === i}" class="h79-jack ${!p.epoch ? "empty" : ""} ${open ? "active" : ""}">
        <span>${portName(p.path)}<i></i></span>${icon(p.fixture)}
        <strong>${title}</strong><small>${text}</small><small data-counter="${i}">${activity(p)}</small></button>`;
    }
    const group = (name, first, end) => `<div><div class="h79-rail">${name}</div>
      <div class="h79-bank">${state.ports.slice(first, end).map((p, j) => jackCard(p, first + j)).join("")}</div></div>`;
    $("h79-tree").innerHTML = group("Main hub", 0, 3) + group("Second hub · via port 1", 3, 7);
  }

  function detail() {
    const p = state.ports[selected];
    const heading = `<p class="h79-small">Socket ${portName(p.path)}${p.epoch ? "　/　" + (state.fixtures[p.fixture]?.source ?? "Custom") : ""}</p>`;
    $("h79-import").hidden = !!p.epoch;
    if (!p.epoch) {
      $("h79-detail").innerHTML = heading + '<h2>Add a device</h2><div class="h79-pick">' +
        state.fixtures.map((f, index) => `<button data-plug="${index}">${icon(index)}
          <span>${f.name}<small>${f.source}</small></span></button>`).join("") + "</div>";
      return;
    }
    const rows = p.options.map((o, j) => {
      const format = o.hz ? o.channels + "ch · " + o.bits + " bit · " + o.hz / 1000 + " kHz" :
        o.kind === "Storage" ? "Read only · 512 B blocks" : o.kind === "APC panel" ? "Cable 2 · Pads + LED replies" :
        (o.kind === "MIDI IN" ? "From device" : "To device") + " · Cable " + (o.cable + 1);
      const extra = "IF " + o.interface + (o.alt ? "." + o.alt : "") + " · EP " + hex(o.ep) + (o.ep2 ? " + " + hex(o.ep2) : "") +
        (o.hz ? " · " + (o.packet + o.feedback) + " B/ms" : "");
      const status = o.lease ? number(o.units) + " " + unit(o) : o.status === "ok" ? number(o.bufferBytes) + " B" : o.status;
      return `<div class="h79-option ${o.lease ? "live" : ""}">
        <div><b>${jack(o)}</b><small>${format}</small><small>${extra}</small></div>
        <span class="h79-count ${o.status !== "ok" && !o.lease ? "blocked" : ""}" data-units="${j}">${status}</span>
        <button data-stream="${j}" aria-label="${o.lease ? "Close" : "Open"} ${jack(o)}" aria-pressed="${!!o.lease}">${o.lease ? "Close" : "Open"}</button></div>`;
    }).join("");
    $("h79-detail").innerHTML = `<div class="h79-bar"><div>${heading}<h2>${deviceName(p)}</h2></div>
      <button id="h79-remove">Unplug</button></div>
      <p class="h79-id">${usbId(p.vid)}:${usbId(p.pid)} · USB #${p.addr} · Session ${p.epoch} · ${p.size} B</p>
      ${rows || "<p>No supported streams in this configuration.</p>"}
      ${p.skipped ? '<p class="h79-hint">Some audio modes need a supported clock or format.</p>' : ""}
      ${p.options.some(o => o.kind === "APC panel" && o.lease) ? '<button id="h79-pad">Simulate a pad press</button>' : ""}`;
  }
  function budget() {
    const l = state.limits;
    function bar(name, value, max, suffix) {
      return `<div class="h79-meter"><span>${name}</span><b>${number(value)} / ${number(max)} ${suffix}</b>
        <meter min="0" max="${max}" value="${value}" aria-label="${name}"></meter></div>`;
    }
    $("h79-resources").innerHTML =
      bar("Devices", state.devices, l.devices, "") + bar("MIDI interfaces", state.midiInterfaces, l.midi, "") +
      bar("Transfer pipes", state.pipes, l.pipes, "") + bar("Stream buffers", state.bufferBytes, l.buffers, "B") +
      bar("Audio + feedback", state.bytesPerMs, l.bytes, "B/ms") +
      bar("Periodic time", Math.round(state.periodicNs / 1000), l.ns / 1000, "µs/ms") +
      `<p class="h79-id">${state.streams} / ${l.streams} streams · ${state.descriptorBytes} B parsed</p>
       <p class="h79-hint">${number(state.fixedBytes)} B fixed SRAM, including the ${l.buffers / 1024} KiB pool.</p>`;
    $("h79-limit").checked = state.packetLimit === 64;
    $("h79-release").disabled = !state.streams;
  }
  function journal() {
    $("h79-clock").textContent = number(state.ms) + " ms";
    $("h79-log").innerHTML = trace.slice(-9).reverse().map((e) => {
      const item = (e.path ? "Port " + portName(e.path) + " · " : "") + e.op + (e.kind ? " " + jack(e) : "");
      return `<div class="h79-event"><span>${number(e.ms)} ms</span><strong>${item}</strong>
        <span class="${e.result === "ok" ? "" : "blocked"}">${e.result === "ok" ? e.streams + " open" : e.result}</span>
        <span>${number(e.bufferBytes)} B</span><span>${e.bytesPerMs} B/ms</span></div>`;
    }).join("");
  }
  function stop() {
    stopReplay();
    stopSong();
    clearInterval(timer);
    timer = null;
    $("h79-play").textContent = "▶ Run clock";
    $("h79-play").setAttribute("aria-pressed", "false");
  }
  function action(op, a = 0, b = 0, c = 0, data = "") {
    state = JSON.parse(request(op, a, b, c, data));
    if (op === "scene") {
      const row = state.events.at(-1);
      const audio = row.active.find((s) => s.path === 260 && s.hz);
      const expected = a === 2 ? 2057223990 : a === 3 ? 3502156083 : 0;
      $("h79-reference").textContent = expected ?
        (audio?.fnv32 === expected ? "✓ " + number(audio.payloadBytes) + " PCM bytes · " + audio.kind +
          " checksum matches the uninterrupted native run" : "PCM checksum differs from the native reference") :
        "Most recent events first · Download the last 2,000 events in time order.";
      stop();
      trace = [];
      selected = [3,0,3,1,0,6][a];
      $$("[data-scene]").forEach((el) => el.setAttribute("aria-pressed", +el.dataset.scene === a));
    }
    trace.push(...state.events);
    if (trace.length > 2000) trace.splice(0, trace.length - 2000);
    journal();
    const last = state.events.at(-1);
    music.streams(last, state.ports, op === "advance");
    if (op === "advance") {
      $$("[data-counter]").forEach((el, i) => { el.textContent = activity(state.ports[i]); });
      const p = state.ports[selected];
      p.options?.forEach((o, i) => {
        if (o.lease) document.querySelector(`[data-units="${i}"]`).textContent = number(o.units) + " " + unit(o);
      });
      return;
    }
    tree();
    detail();
    budget();
    const note = $("h79-note");
    note.classList.toggle("warn", last.result !== "ok");
    note.textContent = op === "scene" ? scenes[a] : last.result !== "ok" ? last.result + ". Existing streams are unchanged." :
      op === "unplug" ? "Device removed. Only its own streams were released." :
      op === "plug" || op === "custom" ? "Discovered. Open any listed stream to allocate its buffers." :
      op === "release" ? "All streams released. Devices remain discoverable." :
      op === "pad" ? "Pad 1 pressed. Simulated LED reply on cable 2 · " + last.ledPacket.map(hex).join(" ") :
      op === "limit" ? "Packet limit set to " + state.packetLimit + " B." :
      (op === "open" ? "Opened " : "Closed ") + jack(last) + " on socket " + portName(last.path) + ".";
  }
  $("h79-scenes").onclick = (ev) => {
    const btn = ev.target.closest("[data-scene]");
    if (btn) action("scene", +btn.dataset.scene);
  };
  $("h79-tree").onclick = (ev) => {
    const btn = ev.target.closest("[data-socket]");
    if (!btn) return;
    selected = +btn.dataset.socket;
    $$("[data-socket]").forEach((el) => el.setAttribute("aria-pressed", el === btn));
    detail();
  };
  $("h79-detail").onclick = (ev) => {
    const btn = ev.target.closest("button");
    if (!btn) return;
    const p = state.ports[selected];
    if (btn.id === "h79-remove") action("unplug", p.epoch);
    if (btn.id === "h79-pad") action("pad", state.panel);
    if (btn.hasAttribute("data-plug")) action("plug", selected, +btn.dataset.plug);
    if (btn.hasAttribute("data-stream")) {
      const i = +btn.dataset.stream;
      const o = p.options[i];
      if (o.lease) action("close", o.lease);
      else action("open", p.epoch, i);
      document.querySelector('[data-stream="' + i + '"]')?.focus({ preventScroll: true });
    }
  };
  $("h79-form").onsubmit = (ev) => {
    ev.preventDefault();
    const ids = parseInt($("h79-vid").value + $("h79-pid").value, 16);
    action("custom", selected, ids, +$("h79-hz").value, $("h79-hex").value);
  };
  $("h79-limit").onchange = () => action("limit", Number($("h79-limit").checked));
  $("h79-step").onclick = () => action("advance", 250);
  $("h79-play").onclick = () => {
    if (timer) return stop();
    stopReplay();
    stopSong();
    timer = setInterval(() => action("advance", 250), 250);
    $("h79-play").textContent = "Ⅱ Pause";
    $("h79-play").setAttribute("aria-pressed", "true");
  };
  $("h79-release").onclick = () => { stop(); action("release"); };
  $("h79-export").onclick = () => {
    const blob = new Blob([trace.map((e) => JSON.stringify(e)).join("\n") + "\n"], { type: "application/x-ndjson" });
    const link = document.createElement("a");
    link.href = URL.createObjectURL(blob);
    link.download = "miniMIDI-hub.jsonl";
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 5000);
  };
  document.addEventListener("visibilitychange", () => { if (document.hidden) stop(); });
  action("scene", 0);
  return { stop };
}

// R45 trace. Keep the two clock origins and the pad traffic explicit.
function timingReport() {
  const traces = JSON.parse($("r45-data").textContent);
  const scheduled = $("r45-scheduled"), live = $("r45-live");
  const count = (n) => n.toLocaleString("en-US");
  const ms = (us) => (Math.round(us) / 1000).toFixed(3);
  const available = traces.live.length === 2 && traces.live.every((t) => t.latency_us.length);
  live.disabled = !available;
  $("r45-availability").textContent = available ? "Two separate measurements" : traces.liveNote;
  function show(played) {
    const rows = played ? traces.live : traces.replay;
    scheduled.setAttribute("aria-pressed", !played);
    live.setAttribute("aria-pressed", played);
    $("r45-start").textContent = (played ? "APC key packet at C" : "Scheduled MIDI on C") +
      " → Studio Zero → first nonzero audio packet back at C";
    $("r45-cards").innerHTML = rows.map((r, i) => {
      const values = r.latency_us;
      const pads = Array.from({length: 40}, (_, j) =>
        '<i' + (i && (j === 7 || j === 32) ? ' class="lit"' : '') + '></i>').join("");
      return `<article>
          <div class="r45-pad" aria-hidden="true">${pads}</div>
          <p class="r45-caption">${i ? "Busy" : "Idle"} pads · median</p>
          <strong>${ms(r.median_us)} <small>ms</small></strong>
          <p>${ms(Math.min(...values))}–${ms(Math.max(...values))} ms across ${values.length} attacks</p>
          <div>${r.pairs}/${r.attacks} paired · ${count(r.led_messages)} LED messages</div>
          <div>${count(r.packets)} audio packets · ${r.gaps} gaps</div>
        </article>`;
    }).join("");
    const notes = $("r45-notes");
    const scale = Math.max(8, Math.ceil(Math.max(...rows.flatMap((r) => r.latency_us)) / 1000));
    const size = Math.max(...rows.map((r) => r.latency_us.length));
    function select(n) {
      for (const [j, btn] of [...notes.children].entries()) btn.setAttribute("aria-pressed", n === j);
      $("r45-attack").textContent = "Attack " + (n + 1) + " of " + size;
      $("r45-bars").innerHTML = rows.map((r, i) => {
        const us = r.latency_us[n];
        return `<div><b>${i ? "Busy" : "Idle"}</b><span><i style="width:${(us || 0) / (10*scale)}%"></i></span>
          <strong>${us ? ms(us) + " ms" : "—"}</strong></div>`;
      }).join("");
    }
    notes.replaceChildren();
    for (let n = 0; n < size; n++) {
      const btn = document.createElement("button");
      btn.textContent = played ? n + 1 : ["D4", "A4", "C5", "D5"][n % 4];
      btn.setAttribute("aria-label", "Attack " + (n + 1) + (played ? "" : " " + btn.textContent));
      btn.onclick = () => { select(n); music.timing(n); };
      notes.append(btn);
    }
    select(0);
    $("r45-caption").textContent = "0–" + scale + " ms · " + (played ?
      "Clean attacks in order of arrival. Each pass has its own notes." :
      "Two repeats of D4, A4, C5, D5. Each note lasts 120 ms.");
    const cpu = traces.cpu[played ? "live" : "replay"];
    const workload = cpu.map(([usb, dsp]) => usb.toFixed(2) + "% / " + dsp.toFixed(2) + "%").join(" idle and ");
    $("r45-details").textContent = "Busy pads received four colour messages every 2 ms. Only two corners were lit. " +
      rows.reduce((a,r) => a+r.excluded,0) + " attacks excluded. " +
      (played ? "Player timings are shown without the keys. " :
        "Replay uses the R19 score. C ignored " + traces.rejected + " physical key messages during replay. ") +
      "Studio USB / DSP average load reached " + workload + (played ? " across both phases." : " busy.");
  }
  scheduled.onclick = () => show(false);
  live.onclick = () => show(true);
  show(available);
}
timingReport();

// R84. The session owns only its partial line and pending replies.
// Refresh from the applied settings owner on every new attachment.
function recordingSession() {
  const panel = $("s84-controls"), link = $("s84-link");
  const controls = panel.querySelectorAll("[data-session]");
  const message = (s) => ($("s84-response").textContent = s);
  const wait = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
  const buttons = [link, ...controls];
  let port, reader, writer, remainder = "", latest;
  $("s84-jump").onclick = (e) => {
    e.preventDefault();
    panel.scrollIntoView();
    link.focus({preventScroll:true});
  };
  function update(busy) {
    panel.setAttribute("aria-busy", String(busy));
    link.textContent = port ? "Disconnect" : "Connect R84";
    buttons.forEach((b) => (b.disabled = busy || (b !== link && !port)));
  }
  async function close() {
    try {
      if (reader) {
        try { await reader.cancel(); } finally { reader.releaseLock(); }
      }
    } finally {
      writer?.releaseLock();
      const p = port;
      port = reader = writer = latest = null;
      remainder = "";
      for (const id of ["mode","revision","storage","frame"]) $("s84-" + id).textContent = "—";
      if (p) await p.close();
    }
  }
  async function connect() {
    if (!navigator.serial) throw Error("Use Chrome or Edge on HTTPS or localhost.");
    port = await navigator.serial.requestPort({filters:[{usbVendorId:0xcafe,usbProductId:0x4084}]});
    await port.open({baudRate:115200});
    await port.setSignals({dataTerminalReady:true});
    reader = port.readable.getReader();
    writer = port.writable.getWriter();
    await wait(60);
  }
  const send = (s) => writer.write(new TextEncoder().encode(s));
  async function ask(line) {
    await send(line + "\n");
    const until = performance.now() + 1800;
    while (!remainder.includes("\n")) {
      let timer;
      const timeout = new Promise((_,reject) => {
        timer = setTimeout(() => reject(Error("Reply missing. Reconnect to read back.")), until-performance.now());
      });
      const {done,value} = await Promise.race([reader.read(),timeout]).finally(() => clearTimeout(timer));
      if (done) throw Error("Control session ended. Reconnect to read back.");
      remainder += new TextDecoder().decode(value);
      if (remainder.length>1024) throw Error("Unexpected Studio response.");
    }
    const cut = remainder.indexOf("\n");
    const response = remainder.slice(0,cut).trim();
    remainder = remainder.slice(cut+1);
    return response;
  }
  async function readback(answer) {
    const current = await ask("mm.seq.recordStart()");
    const match = /^read\t(play|firstNote)\t(\d+)$/.exec(current);
    if (!match) throw Error("Unexpected settings reply.");
    const storage = await ask("mm.seq.storage()");
    const state = await ask("mm.seq.state()");
    const scope = await ask("!scope");
    const v = storage.split("\t"), t = state.split("\t");
    if (v.length!==5 || v[0]!=="ramOnly" || t.length!==5 || !scope.startsWith("played=")) {
      throw Error("Unknown Studio build.");
    }
    latest = match[1];
    $("s84-mode").textContent = latest==="play" ? "On Play" : "First note";
    $("s84-revision").textContent = match[2];
    $("s84-storage").textContent = v[2]==="dirty" ? "RAM · modified" : "RAM · baseline";
    $("s84-frame").textContent = t[0]==="true" ? Number(t[3]).toLocaleString("en-US")+" frames" :
      Number(t[1])>=0 ? "Armed" : "Stopped";
    message(answer?.startsWith("busy") ? "Busy · Mode unchanged. Stop before editing." :
      "Board readback · " + current.replaceAll("\t"," ") + " · media closed");
    return {answer,current,storage,state,scope};
  }
  async function act(key) {
    if (key==="link") {
      if (port) {
        await close();
        message("Disconnected · Reconnect to read the current state.");
        return;
      }
      await connect();
      return readback();
    }
    if (key==="lost" || key==="partial") {
      const mode = latest==="play" ? "firstNote" : "play";
      if (key==="partial") await send("mm.seq.recordStart('fir");
      else await send("local a,b,c=mm.seq.recordStart('"+mode+"'); mm.sleep(600); print(a,b,c)\n");
      await wait(65);
      await close();
      message("Disconnected · Outcome unknown. Reconnect to read back before retrying.");
      return;
    }
    const cmd = {
      play:"mm.seq.recordStart('play')", firstNote:"mm.seq.recordStart('firstNote')",
      start:"mm.seq.play()", stop:"mm.seq.stop()", arm:"mm.seq.record(3)"
    }[key];
    return readback(cmd ? await ask(cmd) : null);
  }
  for(const button of buttons) button.onclick=async()=>{
    update(true);
    delete panel.dataset.result;
    try {
      const result=await act(button.dataset.session || "link");
      panel.dataset.result=JSON.stringify(result || {closed:true});
    } catch (e) {
      await close().catch(()=>{});
      message(e.message);
      panel.dataset.result=JSON.stringify({error:e.message});
    } finally { update(false); }
  };
  update(false);
}
recordingSession();

// A recorded take. Waveform and DTR markers come from the same
// verified run. Only explicit playback opens audio.
function sessionTrace() {
  const take = JSON.parse($("s84-data").textContent);
  if (!take) {
    $("s84-report").hidden = true;
    return;
  }
  const {played, mismatch, windows, timing, peaks} = take;
  const number = n => n.toLocaleString("en-US");
  const x = frame => 960 * frame / played;
  const svg = $("s84-wave");
  const peak = Math.max(...peaks);
  const bars = peaks.map((value, i) => {
    const h = Math.max(0.7, value / peak * 49);
    return 'M' + (i*4+2) + ' ' + (61-h) + 'v' + (h*2);
  });
  svg.innerHTML = windows.map(w =>
    '<rect x="' + x(w.begin) + '" width="' + x(w.frames) + '" height="122"/>').join("") +
    '<path d="' + bars.join(" ") + '" stroke-width="2.4"/>';
  $("s84-take").textContent = number(played) + " stereo frames · " + mismatch +
    " mismatches · " + timing.sofErrors + " USB frame gaps";
  $("s84-cost").textContent = "Rendering, checksum and queueing took " + timing.meanRenderUs +
    " µs on average and " + timing.worstRenderUs + " µs at worst per 1,000 µs packet. This measures part of one core.";
  const stories = [
    "Studio reopened. First note was still selected.",
    "Studio sent On Play, then closed before the reply. Readback confirmed the change without a retry.",
    "The UART replay chose On Play while Studio was away. Both controls read the same revision."
  ];
  const buttons = windows.map((w, index) => {
    const b = document.createElement("button");
    b.innerHTML = "<span>0" + (index + 1) + "　" + w.label + "</span><b>" + w.ms + " ms</b>";
    b.onclick = () => {
      music.reconnect(index);
      buttons.forEach((v, i) => v.setAttribute("aria-pressed", i === index));
      svg.querySelectorAll("rect").forEach((r, i) => r.classList.toggle("selected", i === index));
      $("s84-caption").textContent = "Rev " + w.revision + " · " + number(w.frames) +
        " frames while disconnected. " + stories[index];
    };
    $("s84-picks").append(b);
    return b;
  });
  buttons[1].click();
}
sessionTrace();

// R127 · Reference samples cross the pinned R120 slots inside the WASM model.
function bridgeWorkbench(m, stopClock) {
  const stress = m.cwrap("r127Run", "string", ["number", "number", "number"]);
  const mode = $("r127-mode"), ppm = $("r127-ppm"), feedback = $("r127-correct");
  const button = $("r127-run"), result = $("r127-result");
  const tracks = $$(".r127-track");
  const listen = [$("r127-hear-a"), $("r127-hear-c")];
  const clips = [];
  let generation = 0;
  function paint() {
    for (const [j, id] of ["r127-ac", "r127-ca"].entries()) {
      const ptr = m._r127Play(mode.selectedIndex, j) / 2;
      if (!ptr) throw Error("No stereo return");
      const samples = clips[j] = m.HEAP16.slice(ptr, ptr + 192000);
      const points = [];
      for (let ch = 0; ch < 2; ch++) {
        const y = ch * 32 + 15;
        points.push('<text x="0" y="' + (y + 4) + '" font-size="12">' + "LR"[ch] + "</text>");
        for (let x = 0; x < 128; x++) {
          let peak = 0;
          for (let f = 750 * x; f < 750 * (x + 1); f++) peak = Math.max(peak, Math.abs(samples[2*f+ch]));
          const height = Math.max(1, peak / 210);
          points.push('<rect x="' + (18 + 3*x) + '" y="' + (y - height/2) + '" width="2" height="' + height + '"/>');
        }
      }
      $(id).innerHTML = '<svg aria-hidden="true" viewBox="0 0 402 62" preserveAspectRatio="none" fill="currentColor">' + points.join("") + "</svg>";
    }
  }
  function toggle() { listen.forEach(b => b.disabled = !mmSound.enabled); }
  listen.forEach((b, j) => b.onclick = () => {
    stopClock();
    mmSound.pcm(clips[j], false, 2);
  });
  document.addEventListener("mm-sound-change", toggle);
  function reset() {
    generation++;
    button.disabled = false;
    button.textContent = "Run 40 seconds";
    tracks.forEach((t, i) => {
      t.firstChild.style.cssText = "width:0";
      $("r127-fill-" + "ac"[i]).textContent = (i ? "Charlie" : "Alpha") + " playback buffer";
    });
  }
  for (const select of [mode, ppm, feedback]) select.onchange = () => {
    mmSound.stop();
    reset();
    if (select === mode) paint();
    result.textContent = "Run the bridge to check the new settings.";
  };
  button.onclick = () => {
    stopClock();
    const ticket = ++generation;
    button.disabled = true;
    result.textContent = "Comparing signed stereo frames in both directions…";
    function step(first) {
      if (ticket !== generation) return;
      const stats = JSON.parse(stress(first ? mode.selectedIndex : -1, +ppm.value, +feedback.value));
      button.textContent = Math.ceil(stats.ms / 1000) + " / 40 s";
      for (const [i, desk] of [stats.a, stats.c].entries()) {
        const [low, high] = desk.out;
        const t = tracks[i];
        t.classList.toggle("bad", !!desk.fault);
        t.firstChild.style.marginLeft = low / 3.84 + "%";
        t.firstChild.style.width = (high - low) / 3.84 + "%";
        $("r127-fill-" + "ac"[i]).textContent = low + "–" + high + " / 384 frames";
      }
      const fault = stats.a.fault || stats.c.fault;
      if (!fault && stats.ms < 40000) return requestAnimationFrame(() => step(false));
      button.disabled = false;
      button.textContent = "Run 40 seconds";
      result.textContent = fault ?
        (stats.a.fault ? "Alpha" : "Charlie") + " lost continuity after " + (fault / 1000).toFixed(3) + " s. Follow feedback and replay." :
        "40 s · " + number(stats.a.frames + stats.c.frames) + " frames compared · " + stats.errors + " mismatches · " +
        number(stats.a.changes + stats.c.changes) + " adjusted USB packets.";
    }
    requestAnimationFrame(() => step(true));
  };
  reset();
  paint();
  toggle();
}

// Generated R143 pulses with the measured R122 onset differences. No live I/O.
function rimWorkbench(stopClock) {
  const spans = JSON.parse($("r143-clip").textContent);
  const takes = JSON.parse($("r122-data").textContent);
  const source = $("r122-source"), beat = $("r122-beat");
  takes.model = Array(48).fill(-144);
  const gapAt = j => takes[source.value][(Number(beat.value) - 1 + j) % 48];
  function median() {
    const sorted = [...takes[source.value]].sort((a,b) => a - b);
    return -(sorted[23] + sorted[24]) / 2;
  }
  const delay = $("r143-delay"), hear = $("r143-hear"), slow = $("r143-slow");
  function render() {
    const shift = +delay.value, gap = gapAt(0) + shift;
    $("r122-at").textContent = beat.value + " / 48";
    $("r122-median").textContent = "Median rim lead · " + median() + " frames (" +
      (median()/48).toFixed(2) + " ms) at 48 kHz · " + (source.value === "model" ? "Simulated" : "Measured on R9");
    $("r143-value").textContent = shift + " frames";
    delay.setAttribute("aria-valuetext", shift + " frames, " + (shift / 48).toFixed(2) + " milliseconds");
    $("r143-result").textContent = gap ?
      "Rim " + (Math.abs(gap) / 48).toFixed(2) + " ms " + (gap < 0 ? "early" : "late") : "Aligned · 0 frames";
    for (const [ch, id] of ["r143-left", "r143-right"].entries()) {
      const samples = spans.find(s => s[0] === ch)[2];
      const x = 288 + ch * gap;
      const path = samples.map(v => "V" + (-v / 224) + "h1").join("");
      $(id).innerHTML = '<path stroke="currentColor" fill="none" stroke-width="1.7" vector-effect="non-scaling-stroke" d="M0 0H' +
        x + path + 'V0H576"/>';
    }
  }
  function play(speed) {
    stopClock();
    const pcm = new Int16Array(24000 * 2 * speed);
    for (const [ch, at, samples] of spans) {
      // R143 right-channel spans already lead each click by 144 frames.
      const offset = 144 + gapAt(Math.floor(at / 6000)) + Number(delay.value);
      let i = (at + ch * offset) * speed * 2 + ch;
      for (const sample of samples) for (let j = 0; j < speed; j++, i += 2) pcm[i] = sample;
    }
    mmSound.pcm(pcm, false, 2);
  }
  function gate() { hear.disabled = slow.disabled = !mmSound.enabled; }
  hear.onclick = () => play(1);
  slow.onclick = () => play(8);
  delay.oninput = () => { mmSound.stop(); render(); };
  beat.oninput = delay.oninput;
  $("r122-align").onclick = () => { delay.value = median(); delay.oninput(); };
  source.onchange = () => { beat.value = "1"; delay.value = "0"; delay.oninput(); };
  if (location.hash === "#hub" && new URLSearchParams(location.search).get("take") === "811") {
    requestAnimationFrame(() => source.closest("section").scrollIntoView());
  }
  $("r143-reset").onclick = () => { delay.value = "0"; delay.oninput(); };
  document.addEventListener("mm-sound-change", gate);
  render();
  gate();
}

// R102 · Follow one recorded USB transaction at a time. Both timing marks
// on the graph use Bravo's clock. Playback follows Alpha's receipt times.
function measured102(module, stopClock) {
  const request = module.cwrap("r102Trace", "string", ["number", "number"]);
  const mode = $("r102-mode"), take = $("r102-take"), play = $("r102-play");
  const seek = $("r102-seek"), graph = $("r102-bars"), pad = $("r102-pad");
  const ms = us => (us / 1000).toFixed(3) + " ms";
  const names = {62: "D4", 65: "F4", 69: "A4", 74: "D5"};
  let events, frame = 0, bar = -1;
  pad.innerHTML = sequence(40, () => "<i></i>");
  function select(index) {
    const current = Math.floor(index / 24);
    if (bar !== current) {
      bar = current;
      $("r102-bar").textContent = "Bar " + (bar + 1) + " of 8";
      graph.innerHTML = sequence(24, i => {
        const [,, transfer, reply] = events[24 * bar + i];
        return '<i data-packet="' + (24 * bar + i) + '" title="' + ms(transfer) + ' · ' + ms(reply) +
          '"><b style="height:' + reply / 40 + '%"><em style="height:' + (100 * transfer / reply) + '%"></em></b></i>';
      });
    }
    const [,, transfer, reply, service, dispatch, cable, status, key, value, held, pedal, kick, lamp] = events[index];
    const control = status === 176, on = status === 144;
    const label = cable ? (control ? "K8 · " + value : on ? "Kick · " + kick : "Pad released")
      : control ? "Pedal " + (pedal ? "down" : "up") : names[key] + (on ? " · " + value : " released");
    const route = cable ? "Cable 1 · Panel" : "Cable 0 · Keys";
    $("r102-cable").textContent = route;
    $("r102-action").textContent = label;
    $("r102-state").textContent = held + " held · " + (pedal ? "sustain" : "pedal up");
    $("r102-time").textContent = ms(reply) + " return";
    $("r102-position").textContent = index + 1 + " / 192";
    $("r102-detail").textContent = "Packet " + (index + 1) + " took " + ms(transfer) +
      " to complete at Bravo. On Alpha the MIDI callback followed the host transfer by " + service +
      " µs. Dispatch took another " + dispatch + " µs. The matching reply reached lamp " + lamp +
      " at " + ms(reply) + " from submission. Each board timed its own intervals.";
    seek.value = index;
    seek.setAttribute("aria-valuetext", (index + 1) + " of 192, " + route + ", " + label +
      ", transfer " + ms(transfer) + ", return " + ms(reply));
    graph.querySelector(".now")?.classList.remove("now");
    graph.children[index % 24].classList.add("now");
    pad.querySelector(".on")?.classList.remove("on");
    pad.children[(4 - Math.floor(lamp / 8)) * 8 + lamp % 8].classList.add("on");
  }
  function stop() {
    if (frame) {
      cancelAnimationFrame(frame);
      mmSound.stop();
    }
    frame = 0;
    play.textContent = "Replay 8 bars";
  }
  function change() {
    stop();
    const data = JSON.parse(request(+mode.value, take.selectedIndex));
    if (data.events?.length !== 192) {
      $("r102-caption").textContent = "The saved MIDI take did not match the score.";
      for (const control of [mode, take, seek, play]) control.disabled = true;
      return;
    }
    events = data.events;
    $("r102-in").textContent = ms(data.in95);
    $("r102-out").textContent = ms(data.rt95);
    $("r102-worst").textContent = ms(data.rtMax);
    $("r102-lights").textContent = number(data.lights);
    $("r102-irq").textContent = (100 * data.irq / data.window).toFixed(2) + "%";
    $("r102-peak").textContent = data.peak + " µs";
    $("r102-caption").textContent = number(data.packets) + " replies over 3 takes · 0 lost · " +
      number(data.pictures) + " full repaints in this take";
    for (const control of [mode, take, seek, play]) control.disabled = false;
    bar = -1;
    select(+seek.value);
  }
  function notes() {
    const rows = [], pending = new Map();
    for (const [us,,,,,, cable, status, key, value,, pedal, kick] of events) {
      const t = us / 1e6;
      if (kick) {
        rows.push([35, t, .135, .0011 * kick, "sine", 0], [52, t, .038, .0005 * kick, "triangle", 0]);
      } else if (!cable && status === 144) {
        pending.set(key, {key, t, value, down: true});
      } else if (!cable) {
        if (status === 128) pending.get(key).down = false;
        if (!pedal) for (const n of pending.values()) if (!n.down) {
          rows.push([n.key, n.t, t - n.t, .00072 * n.value, "triangle", (n.key - 68) / 18]);
          pending.delete(n.key);
        }
      }
    }
    return rows;
  }
  play.onclick = () => {
    if (frame) return stop();
    stopClock();
    if (mmSound.enabled) mmSound.score(notes());
    play.textContent = "Stop replay";
    const start = performance.now();
    let index = 0;
    select(0);
    function tick(now) {
      const us = (now - start) * 1000;
      const previous = index;
      while (index < 191 && events[index+1][0] <= us) ++index;
      if (index !== previous) select(index);
      if (us >= 16000000) return stop();
      frame = requestAnimationFrame(tick);
    }
    frame = requestAnimationFrame(tick);
  };
  graph.onclick = event => {
    const col = event.target.closest("[data-packet]");
    if (col) { stop(); select(+col.dataset.packet); }
  };
  seek.oninput = () => { stop(); select(+seek.value); };
  mode.onchange = take.onchange = change;
  const tip = () => $("r102-tip").textContent = mmSound.enabled
    ? "Sound on · Browser preview from the MIDI trace" : "Enable sound for a local preview.";
  document.addEventListener("mm-sound-change", tip);
  tip();
  change();
  return stop;
}

// R112. Matched takes from r112/results/runs.csv. The envelope comes from
// 250 ms peak windows of the CRC-checked local score, before MP3 encoding.
function measured112(stopClock) {
  const cases = [
    [30.46, 63.55, 344, 892, 71060, 0, "Preloading left the most time for the rest of the player."],
    [34.82, 63.57, 397, 947, 71005, 974848, "One bulk packet per frame. A 2 KiB read took about 34 ms."],
    [62.43, 63.47, 874, 878, 71005, 5525504, "Burst reads cut 2 KiB from 34 ms to 6 ms. The busiest USB frame had 126 µs left."],
    [77.46, 63.41, 871, 553, 120065, 7929856, "Scattered 32 KiB reads shared the hub with 2,183 full repaints. All 192 MIDI replies arrived."],
  ];
  const peaks = [
    7027,6458,4694,4191,8848,6209,8770,4307,14113,11039,9216,8898,10912,9408,10727,9539,
    8014,6449,4699,4817,7390,7841,8019,5369,7615,5244,4079,4239,6723,5697,5860,5118,
    4326,5318,4699,2652,5227,5023,2937,4150,4276,5348,4079,2763,5078,5697,3520,5118,
    7177,6449,4699,4193,7364,6209,8019,4307,7615,5244,4079,4239,6723,5697,5860,5118,
  ];
  const mode = $("r112-mode"), play = $("r112-play"), cue = $("r112-solo"), wave = $("r112-wave");
  const meters = $$(".r112-track i");
  wave.innerHTML = peaks.map(v => '<i style="height:' + Math.round(100*v/14113) + '%"></i>').join("");
  let animation = 0, last = -1;
  function paint() {
    const [usb, dsp, peak, note, lamps, bytes, why] = cases[mode.selectedIndex];
    $("r112-usb").textContent = usb + "%";
    $("r112-dsp").textContent = dsp + "%";
    meters[0].style.width = usb + "%";
    meters[1].style.width = dsp + "%";
    $("r112-peak").textContent = peak + " / 1,000 µs";
    $("r112-note").textContent = (note / 1000).toFixed(3) + " ms";
    $("r112-lamps").textContent = number(lamps);
    $("r112-bytes").textContent = number(bytes / 1024) + " KiB";
    $("r112-why").textContent = why;
  }
  function stop() {
    if (animation) {
      cancelAnimationFrame(animation);
      mmSound.stop();
    }
    animation = 0;
    last = -1;
    wave.querySelector(".now")?.classList.remove("now");
    $("r112-bar").textContent = "8 bars · 120 BPM";
    play.textContent = "Replay 8 bars";
  }
  function start(offset) {
    stopClock();
    const startTime = performance.now();
    let elapsed = () => (performance.now() - startTime) / 1000;
    const duration = offset ? 2 : 16;
    if (mmSound.enabled) mmSound.clip("audio/r112.mp3", {
      offset, duration, started: (ctx, at) => { elapsed = () => Math.max(0, ctx.currentTime - at); }
    });
    play.textContent = "Stop replay";
    function tick() {
      const t = elapsed();
      if (t >= duration) return stop();
      const position = Math.floor((offset + t) * 4);
      if (position !== last) {
        wave.children[last]?.classList.remove("now");
        wave.children[position].classList.add("now");
        last = position;
        const bar = Math.floor(position / 8) + 1;
        $("r112-bar").textContent = "Bar " + bar + " · " +
          (bar === 3 ? "Delta answers" : bar === 5 || bar === 6 ? "Break" : "Band");
      }
      animation = requestAnimationFrame(tick);
    }
    tick();
  }
  function tip() {
    $("r112-tip").textContent = mmSound.enabled ? "Local stereo render · Delta enters at 4.125 s." :
      "Silent replay · Enable sound for the matching stereo render.";
  }
  mode.onchange = paint;
  play.onclick = () => animation ? stop() : start(0);
  cue.onclick = () => start(4);
  document.addEventListener("mm-sound-change", tip);
  play.disabled = cue.disabled = mode.disabled = false;
  paint();
  tip();
  return stop;
}
