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
function view(id) {
  if (page === "bench" && id !== page) studio.stop();
  if (page === "concert" && id !== page) concert.stop();
  const reports = ["concert", "roles"];
  if (reports.includes(id) || reports.includes(location.hash.slice(1))) {
    const hash = reports.includes(id) ? "#" + id : "";
    history.replaceState(null, "", location.pathname + location.search + hash);
  }
  for (const name of reports) {
    $(name + "-view").hidden = id !== name;
    document.body.classList.toggle("in-" + name, id === name);
  }
  page = id;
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

let audio, source;
async function solo(i, url = "/capture.wav") {
  audio ??= new AudioContext();
  await audio.resume();
  source?.stop();
  const wav = await audio.decodeAudioData(await (await fetch(url)).arrayBuffer());
  const one = audio.createBuffer(1, wav.length, wav.sampleRate);
  one.copyToChannel(wav.getChannelData(i), 0);
  source = audio.createBufferSource();
  const gain = audio.createGain();
  gain.gain.value = 0.45;
  source.buffer = one;
  source.connect(gain);
  gain.connect(audio.destination);
  source.start();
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
    const response = await fetch("/results.json");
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
    '<div class="panel"><div class="between"><h2>Recorded test tones</h2><a href="/tones.wav" download>WAV ↓</a></div><p class="hint">Solo one channel from the actual Pico recording.</p><div class="actions solos">' +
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
      (b.onclick = () => solo(Number(b.dataset.solo), "/tones.wav").catch((e) => showError(e.message))),
  );
}

// Silent R29 replay. One record per 100 ms of A's captured return. The
// embedded data holds peak magnitude and control metadata only.
const concert = (() => {
  const b = Uint8Array.from(atob($("r29-data").textContent), (ch) => ch.charCodeAt(0));
  const trace = new DataView(b.buffer);
  const position = $("r29-position");
  const button = $("r29-play");
  const pads = $("r29-pads");
  const paths = ["", ""];
  let animation = 0;
  let start;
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
    button.textContent = "▶ Replay trace · 4×";
  }
  function frame(now) {
    const tick = Math.min(1200, Math.max(0, Math.round((now - start) / 25)));
    draw(tick);
    if (tick >= 1200) stop();
    else animation = requestAnimationFrame(frame);
  }
  button.onclick = () => {
    if (animation) return stop();
    if (+position.value === 1200) draw(0);
    start = performance.now() - position.value * 25;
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
    };
  });
  document.addEventListener("visibilitychange", () => { if (document.hidden) stop(); });
  draw(+position.value);
  return { stop };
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
  };
  boot.onchange = show;
  show();
}
function reportRoute() {
  const target = location.hash.slice(1);
  if (["concert", "roles"].includes(target)) view(target);
  else if (["concert", "roles"].includes(page)) view("designer");
}
window.addEventListener("hashchange", reportRoute);
reportRoute();
try {
  roleModel();
} catch {
  $("r50-mode").textContent = "Static view";
  $("r50-explain").textContent = "Enable WebAssembly to try the firmware selector. The measurements below are available offline.";
  $$(".r50-controls button, .r50-controls select").forEach((el) => (el.disabled = true));
}
