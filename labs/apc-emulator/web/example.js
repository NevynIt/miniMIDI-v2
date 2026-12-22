(() => {
  "use strict";
  const $ = selector => document.querySelector(selector);
  const device = $("apc-key-25");
  const input = device.ports.feedback;
  const preview = ApcPreview();
  const keys = preview.instrument();
  device.addEventListener("midioutput", e => keys.midi(e.detail));
  if (location.protocol !== "file:") {
    const menu = document.createElement("nav");
    menu.setAttribute("aria-label", "APC examples");
    for (const [title, href, style] of [
      ["Instrument library", "./r135/", "lab-link"],
      ["Eight bars on Alpha", "./r101/"],
      ["Play Night 8", "./set.html", "night-link"],
      ["APC Live duet", "./shared/"],
      ["Two APCs", "./pair.html"],
      ["Three surfaces", "./r94/"],
      ["Files under sustain", "./r85.html"],
      ["Page chooser", "./map.html?build=r68-2", "chooser-link"],
      ["Files & naming", "./surfaces.html#files", "files-link"],
      ["Try surfaces", "./surfaces.html", "surface-link"],
    ]) {
      const link = document.createElement("a");
      link.href = href;
      link.textContent = title;
      link.className = style || "lab-link";
      menu.append(link);
    }
    $("header").append(menu);
  }

  function keyboard(active) {
    $("#focus").textContent = active ? "Keyboard active" : "Enable keyboard";
    $("#focus").classList.toggle("active", active);
  }
  device.addEventListener("focusin", () => keyboard(true));
  device.addEventListener("focusout", () => keyboard(false));
  const focus = () => device.focus({ preventScroll: true });
  $("#focus").onclick = focus;
  $("#help").onclick = () => $("dialog").showModal();
  $("dialog").onclose = focus;
  $("#velocity").oninput = e => {
    device.velocity = e.target.valueAsNumber;
    $("#value").value = device.velocity;
  };

  function describe({ cable, bytes: [status, note, value] }) {
    if (status === 0xb0) {
      return cable ? `Knob ${note - 47} ${value === 1 ? "+" : "−"}` : `Sustain ${value ? "on" : "off"}`;
    }
    const edge = status === 0x90 ? "on" : "off";
    if (!cable) {
      const pitch = ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"][note % 12];
      return `${pitch}${Math.floor(note / 12) - 1} ${edge}`;
    }
    const name = { 81: "Stop all", 91: "Play", 93: "Record", 98: "Shift" }[note]
      ?? (note < 40 ? "Pad " + note : note < 72 ? "Track " + (note - 63) : "Scene " + (note - 81));
    return name + " " + edge;
  }

  const events = $("#events");
  const hex = bytes => bytes.map(v => v.toString(16).padStart(2, "0")).join(" ").toUpperCase();
  device.addEventListener("midioutput", ({ detail }) => {
    const row = document.createElement("li");
    if (detail.cable) row.className = "panel";
    for (const text of [detail.portId, hex(detail.bytes), describe(detail)]) {
      const field = document.createElement("span");
      field.textContent = text;
      row.append(field);
    }
    events.prepend(row);
    if (events.childElementCount > 128) events.lastElementChild.remove();
    events.scrollTop = 0;
  });
  $("#clear-log").onclick = () => events.replaceChildren();

  // An example host, separate from the controller. No MIDI output is looped back.
  let timer;
  function show(message, error = false) {
    $("#result").textContent = message;
    $("#result").classList.toggle("error", error);
  }
  function clear() {
    clearTimeout(timer);
    device.clearLeds();
    show("All lights off.");
  }
  $("#clear-leds").onclick = clear;
  function colors() {
    clear();
    const rows = [
      [0, 0, 5, 0, 36, 0, 0, 32],
      [37, 0, 5, 0, 0, 48, 4, 0],
      [0, 32, 0, 16, 36, 48, 5, 16],
      [36, 32, 0, 0, 32, 48, 0, 36],
      [16, 0, 5, 48, 0, 16, 0, 37],
    ];
    rows.forEach((row, i) => row.forEach((value, col) => {
      device.receive(input, [0x96, (4 - i) * 8 + col, value]);
    }));
    device.receive(input, [0x90, 0x45, 1, 0x90, 0x53, 1]);
    show("Color preset applied.");
  }
  $("#colors").onclick = colors;
  $("#corners").onclick = () => {
    clear();
    const points = [
      [0, 21, "Bottom left · green"], [7, 5, "Bottom right · red"],
      [32, 45, "Top left · blue"], [39, 9, "Top right · orange"],
    ];
    for (const [note] of points) device.receive(input, [0x96, note, 0]);
    show("Baseline · all lights off");
    function step(i) {
      if (i) device.receive(input, [0x96, points[i - 1][0], 0]);
      if (i === points.length) return show("Test complete · all lights off");
      const [note, color, label] = points[i];
      const bytes = [0x96, note, color];
      device.receive(input, bytes);
      show(`${label} · ${hex(bytes)}`);
      timer = setTimeout(() => step(i + 1), 2000);
    }
    timer = setTimeout(() => step(0), 2000);
  };
  $("form").onsubmit = e => {
    e.preventDefault();
    const words = $("#hex").value.trim().split(/\s+/);
    const bytes = words.map(word => parseInt(word, 16));
    if (!words.every(word => /^[0-9a-f]{2}$/i.test(word)) || !device.receive(input, bytes)) {
      return show("Use LED bytes like 96 00 15.", true);
    }
    clearTimeout(timer);
    show("Applied " + hex(bytes) + ".");
  };
  colors();
  keyboard(false);
  device.classList.add("initial");
  device.addEventListener("blur", () => device.classList.remove("initial"), { once: true });
  focus();
})();
