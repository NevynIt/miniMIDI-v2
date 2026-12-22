"use strict";
(async () => {
  const $ = (sel) => document.querySelector(sel);
  const add = (el, tag, text = "") => {
    const node = document.createElement(tag);
    node.textContent = text;
    el.append(node);
    return node;
  };
  const press = (node, on) => node.setAttribute("aria-pressed", on ? "true" : "false");
  const request = async (path) => {
    const res = await fetch(path, { cache: "no-store" });
    if (!res.ok) throw new Error(path + " unavailable (" + res.status + ")");
    return res;
  };
  const [unit, replay] = await Promise.all([
    request("./engine.wasm")
      .then((r) => r.arrayBuffer())
      .then(openReed),
    request("./replay.json").then((r) => r.json()),
  ]);
  const { steps } = replay;
  const preview = ApcPreview();
  // Join the actual 40 ms slices for uninterrupted listening. Use the same
  // player before taking live input, then reset it for the checked walkthrough.
  const phrase = new Int16Array(steps.at(-1).frame * 2);
  for (const step of steps) {
    for (const row of step.commands) unit.raw(...row.slice(0, 8));
    const pcm = unit.render(step.blocks);
    if (checksum(pcm) !== step.crc32) throw Error("Reed audio does not match the replay");
    phrase.set(pcm, step.frame * 2 - pcm.length);
  }
  unit.reset();
  let listening = false;
  const A = 0,
    P = 1,
    W = 2;
  const cards = [$("#apc"), $("#piano"), $("#browser")];
  const names = ["APC", "P-85", "Browser"];
  const titles = ["Drive", "Tone", "Level"];
  const banks = replay.presets.map((p) => p.name);
  const numbers = replay.presets.map((p) => [p.heat, p.tone, p.level]);
  const values = (s) => [s.drive, s.tone, s.level];
  const device = $("apc-key-25");
  device.setKeyLights("pitch");
  const current = (id) => unit.state().peers[id];
  const style = add(device.shadowRoot, "style");
  style.textContent = `
.hint{position:absolute;inset:0;display:grid;place-content:center;text-align:center;
font:700 1.13cqw/1.1 system-ui;letter-spacing:-.03em;white-space:pre;text-transform:none;
color:white;text-shadow:0 1px 3px #111,0 0 2px #111}
.hint.selected{color:#111;text-shadow:none}
.key.sim{background:#a4f0d7}
@container(max-width:739px){.hint{font-size:clamp(7.5px,1.8cqw,11px)}}
@container(min-width:540px) and (max-width:739px) {
  .matrix{grid-template-rows:repeat(6,6.1cqw)}
  .right{grid-template-rows:9cqw 7cqw;gap:1cqw}
  .keybed{height:25cqw}
  .deck{font-size:1.28cqw}
  .hint{font-size:1.41cqw}
}
`;
  const pads = Array.from(device.shadowRoot.querySelectorAll(".pad"), (button) => ({
    n: +button.dataset.note,
    button,
    original: button.getAttribute("aria-label"),
    hint: add(button, "span"),
  }));
  const pianoNotes = [];
  const leds = [...Array.from({ length: 40 }, (_, i) => i), 64, 65, 66];
  const sliders = titles.map((name, i) => {
    const label = add($("#sliders"), "label", name);
    const input = add(label, "input");
    input.type = "range";
    input.max = 127;
    input.min = 0;
    input.setAttribute("aria-label", name);
    const output = add(label, "output");
    input.onfocus = () => act(W, 5, i);
    // A stale gesture cannot turn into a fresh edit halfway through the drag.
    let drag = null;
    input.onpointerdown = (e) => {
      if (e.button === 0) drag = { id: e.pointerId, observed: current(W).rev, blocked: false };
    };
    const end = (e) => {
      if (e.pointerId === drag?.id) drag = null;
    };
    for (const name of ["pointerup", "pointercancel"]) window.addEventListener(name, end, true);
    window.addEventListener("blur", () => {
      drag = null;
    });
    input.oninput = () => {
      if (drag?.blocked) {
        input.value = values(current(W))[i];
        return;
      }
      const code = act(W, 2, i, input.valueAsNumber, 0, drag?.observed);
      if (drag) {
        drag.blocked = code === 3;
        drag.observed = current(W).rev;
      }
    };
    return { input, label, output };
  });
  const bankButtons = banks.map((name, i) => {
    const button = add($("#presets"), "button", name);
    add(button, "span", numbers[i].join(" · "));
    button.onclick = () => act(W, 3, i);
    return button;
  });
  const labelOf = (n) =>
    ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "B♭", "B"][n % 12] +
    (Math.floor(n / 12) - 1);
  const resultText = [
    "Received",
    "Applied",
    "Already set",
    "Stale edit · refreshed",
    "Old feedback ignored",
    "Old session ignored",
    "Duplicate ignored",
    "Disconnected",
    "Invalid",
    "Unassigned",
    "Revision limit",
  ];
  function describe([source, session, seq, op, a, b, c, base]) {
    if (op === 1) {
      if (a === 176) return "K" + (b - 47) + (c === 1 ? " +1" : " −1");
      return ({ 98: "Shift", 86: "Select" }[b] || "Panel " + b) + (a === 144 ? " down" : " up");
    }
    if (op === 0) {
      if (a === 176) return (b === 64 ? "Sustain" : "Left pedal") + (c ? " down" : " up");
      return labelOf(b) + (a === 144 && c ? " down" : " up");
    }
    return [
      "",
      "",
      titles[a] + " to " + b + " from r" + base,
      "Recall " + banks[a] + " from r" + base,
      a ? "Show Presets" : "Show Controls",
      "Focus " + titles[a],
      a ? "Pause feedback" : "Resume feedback",
      "Deliver snapshot",
      a ? "Reconnect" : "Disconnect",
      "Release keys",
      "Release all",
    ][op];
  }
  const list = $("#events");
  function log(packet, code) {
    const r = unit.state(),
      row = document.createElement("li");
    if (code > 2) row.className = "warn";
    for (const field of ["r" + r.rev, names[packet[0]], describe(packet), resultText[code]])
      add(row, "span", field);
    list.prepend(row);
    if (list.children.length > 6) list.lastElementChild.remove();
  }
  const screen = $("canvas"),
    ctx = screen.getContext("2d");
  function wave(pcm) {
    const w = screen.width,
      h = screen.height;
    ctx.clearRect(0, 0, w, h);
    ctx.strokeStyle = "#40655e";
    ctx.lineWidth = 1;
    for (let x = 0; x < w; x += 45) {
      ctx.beginPath();
      ctx.moveTo(x, 4);
      ctx.lineTo(x, h - 4);
      ctx.stroke();
    }
    ctx.strokeStyle = "#83efbb";
    ctx.lineWidth = 2.7;
    ctx.beginPath();
    const start = Math.max(0, pcm.length - 2 * w);
    for (let x = 0; x < w; x++) {
      const sample = pcm[start + 2 * x] || 0;
      ctx.lineTo(x, h / 2 - (sample / 32768) * h * 0.48);
    }
    ctx.stroke();
  }
  function voices(r) {
    $("#voices").textContent = r.gates + " gated · " + r.active + " sounding";
  }
  function feedback(p) {
    if (!p.online) device.clearLeds();
    const bytes = [];
    for (const n of leds) {
      const v = unit.led(n);
      bytes.push(v >> 8, n, v & 127);
    }
    if (p.online && !device.receive(device.ports.feedback, bytes))
      throw new Error("APC feedback invalid");
    for (const { n, button, original, hint } of pads) {
      let label = "";
      if (p.chooser) label = ["Voice", "Presets"][n - 24] || "";
      else if (p.page) label = banks[n - 32] || "";
      else if (n >= 16) label = titles[4 - (n >> 3)] + "\n" + Math.round(((n % 8) * 127) / 7);
      hint.className = "hint" + ((unit.led(n) & 255) === 3 ? " selected" : "");
      hint.textContent = label;
      button.setAttribute("aria-label", label.replace("\n", " ") || original);
    }
    for (const key of device.shadowRoot.querySelectorAll(".key")) {
      key.classList.toggle("sim", !!p.b4 && 48 + device.octave * 12 + Number(key.dataset.index) === 71);
    }
  }
  function draw() {
    const r = unit.state();
    const [a, p, w] = r.peers;
    $("#rev").textContent = "r" + r.rev;
    for (const k of ["drive", "tone", "level"]) {
      $("#" + k).textContent = r[k];
      $("#" + k).nextElementSibling.value = r[k];
    }
    $("#owners").textContent = names.filter((_, i) => r.owners71 & (1 << i)).join(" + ") || "No one";
    voices(r);
    $("#counts").textContent =
      r.conflicts +
      " stale edit" +
      (r.conflicts === 1 ? "" : "s") +
      " · " +
      r.stale +
      " old snapshot" +
      (r.stale === 1 ? "" : "s");
    const page = [
      a.chooser ? "Choose" : a.page ? "Presets" : "Voice",
      p.page ? "Edit" : "Play",
      w.page ? "Presets" : "Controls",
    ];
    for (const [i, s] of r.peers.entries()) {
      const card = cards[i],
        find = (sel) => card.querySelector(sel);
      card.classList.toggle("offline", !s.online);
      card.classList.toggle("behind", s.rev !== r.rev);
      find(".controls").inert = !s.online;
      find(".rev").textContent = (s.online ? "r" : "Offline · r") + s.rev;
      const link = find(".connect");
      link.textContent = s.online ? "Disconnect" : "Reconnect";
      link.setAttribute("aria-label", link.textContent + " " + names[i]);
      const local = find(".local");
      local.replaceChildren();
      add(local, "b", page[i] + " · " + (i === P ? ["Lower", "Upper"] : titles)[s.focus]);
      add(local, "span", "D " + s.drive + "   T " + s.tone + "   L " + s.level);
      press(find(".hold"), s.b4 === 1);
      press(find(".pedal"), s.sustain);
      find(".state").textContent =
        s.b4 === 1 ? "B4 held" : s.b4 === 2 ? "B4 sustained" : s.online ? "B4 up" : "";
    }
    feedback(a);
    press($("#choose"), a.chooser);
    $("#apcHelp").textContent = a.chooser
      ? "Tap a lit pad for Voice or Presets. Repeat Shift + Select to cancel."
      : a.page
        ? "Recall Felt, Reed or Brass with the first three pads. Use Shift + Select to return to Voice."
        : "Turn K1–K3 for Drive, Tone and Level, or tap a value in the first three rows. Shift + Select opens the page chooser.";
    press($("#edit"), p.page);
    for (const { n, button, command } of pianoNotes) {
      if (command) {
        command.textContent = p.page ? ["Lower", "Store off", "Upper", ...banks][n - 21] : "Play";
        button.classList.toggle("muted", !!p.page && n === 22);
        button.setAttribute("aria-label", labelOf(n) + " " + command.textContent);
      }
      button.classList.toggle("on", n === 71 ? !!p.b4 : button.classList.contains("down"));
    }
    $("#pianoHelp").textContent = p.page
      ? "A0 and B0 change the local half. C1, C♯1 and D1 recall a shared preset. Both halves play Reed."
      : "Switch on Left · Edit to turn the low keys into commands. C3 through B4 always play.";
    press($("#voice"), !w.page);
    press($("#banks"), w.page);
    $("#sliders").hidden = !!w.page;
    $("#presets").hidden = !w.page;
    sliders.forEach(({ input, label, output }, i) => {
      output.value = input.value = values(w)[i];
      label.classList.toggle("focused", i === w.focus);
    });
    bankButtons.forEach((button, i) =>
      press(
        button,
        numbers[i].every((v, k) => v === values(w)[k]),
      ),
    );
    press($("#pause"), w.paused);
    $("#pause").textContent = w.paused ? "Resume updates" : "Pause updates";
    $("#late").disabled = !w.delayedRev;
    $("#sync").textContent = !w.online
      ? "Offline"
      : w.rev !== r.rev
        ? "Behind"
        : w.paused
          ? "Paused"
          : "In sync";
    $("#sync").classList.toggle("behind", w.rev !== r.rev);
  }
  let position = 0,
    rehearsing = false,
    timer = 0,
    clearing = false;
  const intro = [$("#title").textContent, $("#detail").textContent];
  const pad = (n) => String(n).padStart(2, "0");
  function guide(title, detail) {
    $("#title").textContent = title;
    $("#detail").textContent = detail;
    $("#progress").value = position;
    $("#steps").textContent = pad(position) + " / " + steps.length;
    $("#run").textContent = timer
      ? "Pause"
      : position === steps.length
        ? "Run again"
        : position
          ? "Resume"
          : "Run replay";
    $("#next").textContent = position === steps.length ? "Restart" : "Step";
  }
  function pause() {
    preview.clear();
    listening = false;
    clearTimeout(timer);
    timer = 0;
    if (position > 0) $("#run").textContent = position === steps.length ? "Run again" : "Resume";
  }
  const pointers = new Map();
  function clearInputs() {
    clearing = true;
    try {
      device.releaseAll();
      pointers.clear();
      for (const { button } of pianoNotes) button.classList.remove("down", "on");
    } finally {
      clearing = false;
    }
  }
  function reset() {
    pause();
    clearInputs();
    unit.reset();
    list.replaceChildren();
    position = 0;
    rehearsing = false;
    wave([]);
    draw();
    guide(...intro);
  }
  function command(packet) {
    const result = unit.raw(...packet);
    log(packet, result);
    return result;
  }
  function act(...input) {
    if (clearing) return;
    if (rehearsing) {
      pause();
      position = 0;
      rehearsing = false;
      guide(
        "Manual play",
        "You have the controls. Run replay or Step starts the example again from Reed.",
      );
    }
    const packet = unit.envelope(...input),
      code = command(packet);
    if (code === 3 || code === 4)
      guide(
        resultText[code],
        code === 3
          ? "The instrument kept its latest values. The surface now shows them. Make the edit again to apply it."
          : "The snapshot belongs to an older revision or connection. The current view stays in place.",
      );
    else if (code === 1)
      guide(
        names[input[0]] + " changed Reed",
        "All connected views with live updates show the latest values. Change a page to see what stays local.",
      );
    draw();
    return code;
  }
  function checksum(pcm) {
    let x = -1;
    for (const byte of new Uint8Array(pcm.buffer)) {
      x ^= byte;
      for (let i = 0; i < 8; i++) x = x & 1 ? (x >>> 1) ^ 0xedb88320 : x >>> 1;
    }
    return (~x >>> 0).toString(16).padStart(8, "0");
  }
  function step(run = false) {
    if (!rehearsing || position === steps.length) {
      reset();
      rehearsing = true;
    }
    const entry = steps[position];
    if (run && !listening && preview.active()) {
      preview.play(phrase.subarray(unit.state().frame * 2), position > 0);
    }
    listening = run && preview.active();
    for (const row of entry.commands) {
      if (command(row.slice(0, 8)) !== row[8])
        throw new Error("Command mismatch at step " + (position + 1));
    }
    const pcm = unit.render(entry.blocks),
      r = unit.state();
    const views = r.peers.map((p) => [p.rev, p.page, p.focus, p.online, p.sustain, p.b4, p.chooser]);
    if (
      r.frame !== entry.frame ||
      r.owners71 !== entry.owners ||
      String([r.rev, ...values(r)]) !== String(entry.values) ||
      String(views) !== String(entry.views) ||
      checksum(pcm) !== entry.crc32
    )
      throw new Error("Replay mismatch at step " + (position + 1));
    if (!run) preview.play(pcm, true);
    position++;
    wave(pcm);
    draw();
    timer = position < steps.length && run ? setTimeout(() => step(true), 2900) : 0;
    guide(entry.title, entry.detail);
  }
  $("#run").onclick = () => (timer ? pause() : step(true));
  $("#next").onclick = () => {
    pause();
    step();
  };
  $("#reset").onclick = reset;
  $("#panic").onclick = () => {
    preview.clear();
    clearInputs();
    const source = [W, A, P].find((id) => current(id).online);
    if (source !== undefined) act(source, 10);
    else unit.render(512); // All gates were released on disconnect. Drain any short tails.
    wave([]);
    draw();
  };
  cards.forEach((card, id) => {
    const find = (s) => card.querySelector(s);
    find(".connect").onclick = () => {
      if (id === A) device.releaseAll();
      if (id === P) {
        pointers.clear();
        for (const { button } of pianoNotes) button.classList.remove("down");
      }
      act(id, 8, +!current(id).online);
    };
    find(".pedal").onclick = () => act(id, 0, 176, 64, current(id).sustain ? 0 : 127);
    find(".hold").onclick = () => {
      if (current(id).b4 === 1) act(id, 0, 128, 71, 0);
      else act(id, 0, 144, 71, 91);
    };
  });
  device.addEventListener("midioutput", ({ detail }) => {
    if (current(A).online) act(A, detail.cable, ...detail.bytes);
  });
  $("#choose").onclick = () => {
    for (const [status, n] of [
      [144, 98],
      [144, 86],
      [128, 98],
      [128, 86],
    ])
      act(A, 1, status, n, status === 144 ? 127 : 0);
  };
  $("#edit").onclick = () => act(P, 0, 176, 67, current(P).page ? 0 : 127);
  function pianoKey(n) {
    const outer = n < 48;
    const black = [1, 3, 6, 8, 10].includes(n % 12);
    const el = outer ? $("#outer") : $("#keys");
    const button = add(el, "button", outer || !black ? labelOf(n) : "");
    const command = outer ? add(button, "span") : null;
    button.setAttribute("aria-label", labelOf(n));
    if (!outer && black) {
      button.className = "black";
      button.style.left = (el.querySelectorAll("button:not(.black)").length / 14) * 100 + "%";
    }
    pianoNotes.push({ button, n, command });
    const down = (id) => {
      if (pointers.has(id) || !current(P).online) return;
      const duplicate = [...pointers.values()].includes(n);
      pointers.set(id, n);
      if (!duplicate) {
        button.classList.add("down");
        act(P, 0, 144, n, 91);
      }
    };
    const up = (id) => {
      if (pointers.get(id) !== n) return;
      pointers.delete(id);
      if (![...pointers.values()].includes(n)) {
        button.classList.remove("down");
        act(P, 0, 128, n, 0);
      }
    };
    button.onpointerdown = (e) => {
      if (e.button) return;
      e.preventDefault();
      button.setPointerCapture(e.pointerId);
      down(e.pointerId);
    };
    for (const name of ["pointerup", "lostpointercapture", "pointercancel"])
      button.addEventListener(name, (e) => up(e.pointerId));
    const code = "key" + n;
    button.onkeydown = (e) => {
      if (e.key === " " || e.key === "Enter") {
        e.preventDefault();
        if (!e.repeat) down(code);
      }
    };
    button.onkeyup = (e) => {
      if (e.key === " " || e.key === "Enter") up(code);
    };
    button.onblur = () => up(code);
    button.onclick = (e) => {
      if (!e.detail && !e.pointerType) {
        down(code);
        up(code);
      }
    };
  }
  for (let n = 21; n <= 26; n++) pianoKey(n);
  for (let n = 48; n <= 71; n++) pianoKey(n);
  $("#voice").onclick = () => act(W, 4, 0);
  $("#banks").onclick = () => act(W, 4, 1);
  $("#pause").onclick = () => act(W, 6, +!current(W).paused);
  $("#late").onclick = () => act(W, 7);
  function leave() {
    if (rehearsing) {
      pause();
      return;
    }
    clearInputs();
    for (let id = 0; id < 3; id++) if (current(id).online) act(id, 9);
  }
  window.addEventListener("blur", leave);
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) leave();
  });
  window.addEventListener("pagehide", leave);
  // Advance exactly one render clock. Waveform and preview share the PCM.
  const advance = preview.stream((blocks) => {
    const pcm = unit.render(blocks);
    const r = unit.state();
    if (r.active || pcm.some((x) => x)) wave(pcm);
    voices(r);
    return pcm;
  });
  setInterval(() => {
    if (!rehearsing) advance();
  }, 8);
  reset();
  document.body.dataset.ready = "true";
})().catch((err) => {
  document.querySelector("#title").textContent = "Reed could not start";
  document.querySelector("#detail").textContent = err.message;
  console.error(err);
});
