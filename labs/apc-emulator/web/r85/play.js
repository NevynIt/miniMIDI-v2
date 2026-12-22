(async () => {
  "use strict";
  const $ = (sel) => document.querySelector(sel);
  const pages = [
    "Patchbay",
    "Steps",
    "Lanes",
    "Patterns",
    "Mixer",
    "Sends",
    "Drums",
    "Files",
    "Voice",
    "Space",
  ];
  const alphabet = Array.from("UVWXYZ \rPQRST\x1b0\bKLMNO789FGHIJ456ABCDE123");
  const names = { "\r": "OK", "\x1b": "ESC", "\b": "DEL", " ": "Space" };
  const modes = ["", "Directory", "Save As", "New name", "Name in use", "Boot choice"];
  const start = $("#start"),
    device = $("apc-key-25");
  device.setKeyLights("pitch");
  const controls = $("#controls"),
    next = $("#next");
  const position = (n) => (4 - (n >> 3)) * 8 + (n % 8);
  const routes = [...document.querySelectorAll("[data-route]")];
  const style = document.createElement("style");
  style.textContent = `.hint{position:absolute;inset:0;display:grid;place-content:center;
    font:700 1.01cqw/1.1 system-ui;text-transform:none;white-space:pre;color:white;
    letter-spacing:-.02em;text-shadow:0 1px 3px #111,0 0 2px #111}
    .hint.key{font-size:1.55cqw}.track .cap:after{content:attr(data-index);
    color:white;font:650 1.15cqw/1.2 system-ui}.scene[data-led] .legend{color:#8cffb5}`;
  device.shadowRoot.append(style);
  const caps = [...device.shadowRoot.querySelectorAll(".pad")].map((b) => {
    const cap = b.appendChild(document.createElement("span"));
    return { b, cap, original: b.getAttribute("aria-label"), n: +b.dataset.note };
  });
  const track = [...device.shadowRoot.querySelectorAll(".track .cap")];
  pages.forEach((s, i) => start.add(new Option(s, i)));
  start.value = "6";
  const api = await R85Trial();
  const preview = ApcPreview();
  const synth = preview.instrument();
  const exchange = api.cwrap("exchange", "string", ["string"]);
  let strategy = 1,
    s,
    sticky = false,
    wait,
    name = "",
    draft = "",
    warned = false;
  const clock = () => Math.floor(performance.now());
  const model = (line, event) => {
    const result = exchange(line);
    if (result === "ERR") throw Error("Input outside the trial range");
    const [fields, visible, typed, wire] = result.split("|");
    const keys =
      "page chooser candidate mode cursor notice writes count revision panel keys b4 sustain attacks releases pedals lifts launches hits other blocked device main pending latch shift".split(
        " ",
      );
    const values = fields.split(" ").map(Number);
    const prev = s;
    s = Object.fromEntries(keys.map((k, i) => [k, values[i]]));
    // Use accepted actions, including delayed CC64 and the hidden-page panic.
    // Musical keys stay live in Files. A chooser pad or typed letter is silent.
    if (!prev || line.startsWith("R ")) preview.clear();
    else {
      const [port, status, n, v] = event || [];
      if (s.sustain !== prev.sustain) synth.sustain(!!s.sustain);
      if (port === 0 && s.attacks > prev.attacks) synth.note(n, n, v * s.main / 127);
      if (port === 0 && s.releases > prev.releases) synth.note(n, n, 0);
      if (port === 1 && status === 144 && n === 81 && v && prev.shift) preview.clear();
      if (s.hits > prev.hits) {
        const part = (n < 16 ? 4 : 0) + ((n % 8) >> 1);
        const velocity = [32, 64, 96, 127][(n & 1) + ((n & 8) >> 2)];
        synth.note(null, [36, 50, 78, 82, 43, 48, 55, 74][part], velocity * s.main / 127, true);
      }
    }
    if (!prev || s.blocked !== prev.blocked) warned = !!s.blocked;
    if (!s.sustain || s.chooser) warned = false;
    name = visible;
    draft = typed;
    if (wire.length) {
      device.receive(
        device.ports.feedback,
        wire.match(/../g).map((x) => parseInt(x, 16)),
      );
      $("#wire").textContent = "Cable 1 · " + wire.length / 6 + " LED updates";
    }
    render();
  };
  function render() {
    const label = $("#labels").checked;
    const preview = $("#preview").checked;
    const edit = s.mode === 2,
      browse = s.mode === 1;
    const confirm = s.mode >= 3;
    const filePage = s.page === 7;
    const lead = warned
      ? "Lift Sustain before trying this chord. Your pedal is already musical."
      : strategy === 0
        ? "Shift + Sustain needs a free pedal. Try the chord with and without Sustain held."
        : strategy === 1
          ? "Hold Shift and tap Select, above Stop. The pedal keeps its musical role."
          : "Hold Shift and tap Track 8. This skips the chooser and takes the Device shortcut.";
    $("#page").textContent = s.chooser ? "Choose a page" : filePage ? modes[s.mode] : pages[s.page];
    $("#guide").textContent = s.chooser
      ? "Release the top right pad for Files. Green marks your current page. Tap green to stay."
      : browse
        ? "Top left opens Save As. Turn K1 to browse. ESC returns to the previous page."
        : edit
          ? "Play the letters or try JAZZ 90. K1 moves the cursor. OK previews the destination."
          : s.mode === 3
            ? "Press and release Track 1 to create the entry. ESC returns to the draft."
            : s.mode === 4
              ? "That name already exists. Track 2 replaces it. ESC keeps the draft."
              : s.mode === 5
                ? "Track 3 selects the boot entry in RAM. ESC cancels."
                : lead;
    $("#name").textContent = !preview
      ? "Hidden"
      : s.chooser
        ? pages[s.candidate] || "—"
        : edit
          ? draft.slice(0, s.cursor) + "▏" + draft.slice(s.cursor)
          : name || "—";
    const notice = [
      "",
      "Type a name",
      "Trim spaces",
      "Reserved name",
      "Name full",
      "",
      "",
      "",
      "",
      "Saved",
      "Replaced",
      "Boot marked",
    ];
    $("#detail").textContent =
      (notice[s.notice] ? notice[s.notice] + " · " : "") +
      s.count +
      " entries · " +
      s.writes +
      (s.writes === 1 ? " write in RAM" : " writes in RAM");
    $("#b4").classList.toggle("on", !!s.b4);
    $("#sustain").classList.toggle("on", !!s.sustain);
    $("#panel").textContent = s.panel + " held";
    $("#panel").classList.toggle("on", !!s.panel);
    $("#hold").setAttribute("aria-pressed", String(sticky));
    $("#hold").textContent = sticky ? "Release B4 + Sustain" : "Hold B4 + Sustain";
    $("#chord").textContent = s.chooser ? "Close chooser" : "Try shortcut";
    next.textContent = s.chooser
      ? "Choose Files"
      : browse
        ? "Type JAZZ 90"
        : edit
          ? draft
            ? "Preview name"
            : "Type JAZZ 90"
          : confirm
            ? ["Save · T1", "Replace · T2", "Set boot · T3"][s.mode - 3]
            : "Open Files";
    $("#cancel").disabled = !s.chooser && !filePage;
    for (const { b, n, cap, original } of caps) {
      const k = position(n);
      const text = s.chooser
        ? pages[k] || ""
        : edit
          ? names[alphabet[n]] || alphabet[n]
          : filePage
            ? n === 13
              ? "ESC"
              : browse
                ? n === 32
                  ? "Save As"
                  : n === 39
                    ? "Boot"
                    : n >= 24 && n < 24 + s.count
                      ? "#" + (n - 23)
                      : ""
                : ""
            : "";
      cap.className = "hint" + (text.length === 1 ? " key" : "");
      if (cap.textContent !== (label ? text : "")) cap.textContent = label ? text : "";
      b.setAttribute("aria-label", text || original);
    }
    track.forEach((el, i) => (el.dataset.index = label ? String(i + 1) : ""));
  }
  function send(port, status, n, v) {
    const event = [port, status, n, v];
    model(["M", clock(), ...event].join(" "), event);
    if (s.latch === 1 || n === 86) {
      clearTimeout(wait);
      wait = setTimeout(() => model("T " + clock()), 45);
    }
  }
  const button = (n, down) => send(1, down ? 144 : 128, n, down ? 127 : 0);
  function tap(...nn) {
    for (const n of nn) {
      button(n, true);
      button(n, false);
    }
  }
  function shortcut() {
    const held = strategy === 0 && (s.sustain || s.latch === 1);
    const second = (on) =>
      strategy === 0
        ? held
          ? null
          : send(0, 176, 64, on ? 127 : 0)
        : button(strategy === 1 ? 86 : 71, on);
    button(98, true);
    second(true);
    if ($("#early").checked) button(98, false);
    second(false);
    if (!$("#early").checked) button(98, false);
  }
  function hold(on) {
    sticky = on;
    send(0, on ? 144 : 128, 71, on ? 95 : 0);
    send(0, 176, 64, on ? 127 : 0);
  }
  function reset() {
    device.releaseAll();
    clearTimeout(wait);
    sticky = warned = false;
    routes.forEach((b, i) => b.setAttribute("aria-pressed", String(i === strategy)));
    model("R " + strategy + " " + start.value + " 0");
  }
  device.addEventListener("midioutput", ({ detail: { cable, bytes } }) => {
    if (!s) return;
    if (sticky && cable === 0 && (bytes[0] === 176 ? bytes[1] === 64 : bytes[1] === 71)) return;
    send(cable, ...bytes);
  });
  window.addEventListener("blur", () => {
    if (sticky) hold(false);
  });
  document.addEventListener("visibilitychange", () => {
    if (document.hidden && sticky) hold(false);
  });
  routes.forEach(
    (b, i) =>
      (b.onclick = () => {
        strategy = i;
        reset();
      }),
  );
  $("#reset").onclick = reset;
  start.onchange = reset;
  $("#preview").onchange = $("#labels").onchange = render;
  $("#hold").onclick = () => hold(!sticky);
  $("#chord").onclick = shortcut;
  $("#cancel").onclick = () => (s.chooser ? shortcut() : tap(13));
  next.onclick = () => {
    if (!s.chooser && s.page !== 7) {
      shortcut();
      if (s.chooser) tap(39);
      return;
    }
    if (s.chooser) return tap(39);
    if (s.mode >= 3) return tap(61 + s.mode);
    if (s.mode === 1) tap(32);
    if (!draft) tap(28, 32, 5, 5, 6, 23, 37, 15, 14);
    else tap(7);
  };
  reset();
  controls.disabled = start.disabled = false;

  const response = await fetch("./r85/summary.json");
  if (!response.ok) throw Error("Measurements unavailable");
  const data = await response.json();
  for (const [number, label] of [
    [data.cases, "cases"],
    [data.writes.toLocaleString("en-US"), "LED updates"],
    [data.gaps, "USB gaps"],
  ]) {
    const box = document.createElement("div");
    box.appendChild(document.createElement("b")).textContent = number;
    box.append(label);
    $("#metrics").append(box);
  }
  for (let i = 0; i < 40; i++) {
    const n = position(i),
      seen = data.visible.includes(n);
    const cell = $("#grid").appendChild(document.createElement("span"));
    cell.textContent = n;
    cell.classList.toggle("unclear", !seen);
    cell.title = "Pad " + n + " · " + (seen ? "observed" : "inconclusive");
    cell.setAttribute("aria-label", cell.title);
  }
  $("#outcome").textContent = data.outcome;
  $("#observations").textContent = data.observations;
})().catch((err) => {
  document.querySelector("#guide").textContent = err.message;
  console.error(err);
});
