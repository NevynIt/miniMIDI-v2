(async () => {
  "use strict";
  const $ = (s) => document.querySelector(s),
    all = (s) => [...document.querySelectorAll(s)];
  const put = (s, v) => {
    const e = $(s);
    if (e.textContent !== v) e.textContent = v;
  };
  const apc = $("apc-key-25"),
    audio = ApcPreview(0.8);
  const m = await LibraryPlayer(),
    st = m._state;
  m._init();
  const name = (i) => m.UTF8ToString(m._name(i));
  const padNames = ["Back", "Page −", "Page +", "Bank −", "Bank +", "Built-in", "Cancel", "Enter"];
  const pageNames = [
    "MIDI",
    "Audio",
    "Mixer",
    "Scenes",
    "Steps",
    "Kit",
    "Voice",
    "Files",
    "FX",
    "Macros",
    "Edit",
    "32 steps",
    "Pages",
    "Name",
    "Library",
  ];
  const style = document.createElement("style");
  style.textContent = `
    .pad[data-caption] .cap::after {content:attr(data-caption);position:absolute;inset:0;display:grid;place-items:center;
      font:700 1.24cqw/1 system-ui;letter-spacing:-.02em;color:#071214;text-shadow:0 0 .25em #ffffff50}
    .pad[data-dim] .cap::after {color:white;text-shadow:0 .06cqw .22cqw black}
    .key[data-chord] {background:linear-gradient(#9fbfb3,#b7ffdf);outline:.24cqw solid #07866c;outline-offset:-.24cqw}`;
  apc.shadowRoot.append(style);
  const pads = [...apc.shadowRoot.querySelectorAll(".pad")],
    keys = [...apc.shadowRoot.querySelectorAll(".key")];
  const lights = new Uint32Array(55),
    items = $("#items");
  const ctx = $("#oled").getContext("2d", { alpha: false }),
    bitmap = ctx.createImageData(128, 64);
  let rows = "",
    lastRow = -1,
    unassigned = 0,
    noticeUntil = 0,
    chord = [],
    endFrame = 0,
    pedal = false,
    held = false;
  const levels = [0, 0];
  const labels = ["DIR", "SF2", "DS", "SF2"];
  const noExt = (s) => s.replace(/\.(dspreset|sf2)$/i, "");
  const address = (b, p) => "B" + String(b).padStart(3, "0") + " P" + String(p).padStart(3, "0");
  const padNote = (i) => (4 - Math.floor(i / 8)) * 8 + (i % 8);
  function midi(c, s, a, v = 0) {
    m._input(c, s, a, v);
    if (c === 1 && s === 144 && a === 81) {
      audio.clear();
      chord = [];
      pedal = false;
    }
  }
  function tap(n) {
    midi(1, 144, n, 127);
    midi(1, 128, n, 0);
  }
  function releaseChord() {
    for (const n of chord) midi(0, 128, n);
    chord = [];
  }
  function drawOLED() {
    const on = st(14),
      p = m._oled(),
      data = bitmap.data;
    for (let y = 0; y < 64; y++)
      for (let x = 0; x < 128; x++) {
        const i = 4 * (128 * y + x),
          lit = on && m.HEAPU8[p + x + 128 * (y >> 3)] & (1 << (y & 7));
        data[i] = lit ? 172 : 7;
        data[i + 1] = lit ? 251 : 23;
        data[i + 2] = lit ? 226 : 19;
        data[i + 3] = 255;
      }
    ctx.putImageData(bitmap, 0, 0);
    put("#wire", $("#absent").checked ? "ABSENT" : on ? "SIMULATED" : "CONNECTING");
    const alt = st(2)
      ? "Panic. Release Shift and Stop, then press Play."
      : st(11)
        ? Array.from({ length: 8 }, (_, i) => m.UTF8ToString(m._line(i)))
            .filter(Boolean)
            .join(" · ")
        : pageNames[st(0)];
    $("#oled").setAttribute("aria-label", on ? alt : "OLED disconnected");
  }
  function directory(open, panic) {
    const total = st(8),
      count = st(5),
      at = st(6) - st(7);
    const signature = [open, count, st(7), name(-5), st(4), st(16), st(17), st(10) === 7].join("/");
    if (signature !== rows) {
      rows = signature;
      items.replaceChildren();
      lastRow = -1;
      if (open)
        for (let i = 0; i < count; ++i) {
          const row = document.createElement("button"),
            type = document.createElement("span"),
            text = document.createElement("span");
          const kind = m._item(i, 0);
          type.className = "type";
          type.textContent = labels[kind];
          row.dataset.kind = kind;
          text.textContent = name(i);
          row.title = text.textContent;
          if (kind === 3) type.textContent = address(m._item(i, 1), m._item(i, 2));
          row.append(type, text);
          if (m._item(i, 3)) {
            const badge = document.createElement("span");
            badge.className = "live";
            badge.textContent = "LIVE";
            row.append(badge);
          }
          row.dataset.index = i;
          row.onclick = () => {
            tap(padNote(i));
          };
          items.append(row);
        }
    }
    for (const [i, row] of [...items.children].entries()) {
      row.disabled = !!panic;
      row.setAttribute("aria-pressed", i === at);
    }
    if (lastRow !== at && items.children[at]) {
      const row = items.children[at];
      const delta = row.getBoundingClientRect().top - items.getBoundingClientRect().top;
      if (delta < 0 || delta + row.offsetHeight > items.clientHeight)
        items.scrollTop += delta - items.clientHeight / 2 + row.offsetHeight / 2;
      lastRow = at;
    }
    put("#folder", open ? name(-3) : pageNames[st(0)]);
    $("#folder").title = name(-5) || "Library";
    put("#counter", open && total ? st(6) + 1 + " / " + total : "");
    $("#paging").hidden = !open || total <= 32;
    $("#program").hidden = !open || !st(25) || total <= 1;
    $("#program button").disabled = !!panic;
    const err = st(10) === 7,
      busy = st(32),
      kind = st(29);
    const action = !open
      ? "Open library"
      : err
        ? "Retry"
        : busy
          ? "Loading…"
          : kind === 0
            ? "Open folder"
            : kind === 1
              ? "Open bank"
              : "Load preset";
    put("#enter", action);
    $("#enter").disabled = !!(panic || st(26) || (open && (busy || (!err && !name(-4)))));
    $("#cancel").disabled = !!(!busy || panic || !open);
    $("#stock").disabled = !!(!open || panic || (!st(4) && !busy));
    $("#up").disabled = !!(!open || !name(-5) || panic);
    for (const e of all(".paging button")) e.disabled = !!panic;
    const help = panic
      ? "Release Shift and Stop. Press Play to resume."
      : st(26)
        ? "Stop the rehearsal to browse."
        : !open
          ? "The library stays on the Reed part. Use the other pages normally."
          : err
            ? "The previous sound stays live. Retry or select a different item."
            : busy
              ? "Keep playing. The change applies to new notes when ready."
              : kind === 3
                ? "K1 for presets, K2 for pages, K3 for banks. Enter loads the highlighted preset."
                : kind === 1
                  ? "Open this SoundFont, then select and load a preset."
                  : kind === 0
                    ? "Use the arrows to enter a folder or go back. Long names scroll on the OLED."
                    : "Load with the bottom-right pad. The green pad returns to built-in Reed.";
    put("#hint", help);
  }
  function paint() {
    apc.setKeyLights(new Uint8Array(m.HEAP16.buffer, m._keyLights(0), 73));
    const panic = !!st(2),
      page = st(0),
      open = page === 14,
      live = st(4),
      busy = st(32),
      playing = st(1);
    audio.panic(panic);
    if (panic) {
      pedal = false;
      chord = [];
    }
    const source =
      live === 2
        ? "Decent Sampler · C4–C7"
        : live === 3
          ? "Decent Sampler · 8 hits · C2–C♯3 · trimmed"
          : live
            ? "SoundFont 2 · " + address(st(16), st(17))
            : "Flash + synth · layered Reed";
    const otherPart = [4, 5, 6, 8, 11].includes(page) && st(40) !== 2;
    put("#live", otherPart ? name(-8) : noExt(name(-1)));
    $("#live").title = name(-6) || "Built-in";
    put("#mapping", otherPart ? "APC Live · selected part" : source);
    $("#mapping").title = source;
    put("#pick", open ? name(-4) || "Searching…" : pageNames[page]);
    if (unassigned !== st(20)) {
      unassigned = st(20);
      noticeUntil = performance.now() + 1500;
    }
    const status = panic
      ? "Panic · press Play to resume"
      : open
        ? name(-2) +
          (st(10) === 3 ? " · " + st(9) + "%" : "") +
          (st(29) === 3 ? " · " + address(st(30), st(31)) : "")
        : name(-7);
    put(
      "#status",
      open && !panic && !busy && performance.now() < noticeUntil ? "Outside this key map" : status,
    );
    $("#strip").classList.toggle("busy", !!busy);
    $("#strip").classList.toggle("error", st(10) === 7 || panic);
    $("#progress").value = st(9);
    put(
      "#beat",
      panic ? "Panic" : playing ? "Step " + (st(28) + 1) + " · " + st(37) + " BPM" : "Stopped",
    );
    put("#master", "Main " + st(3));
    put("#play", playing ? "Ⅱ Pause" : "▶ Play band");
    $("#play").disabled = !!st(26);
    $("#pedal").disabled = $("#chord").disabled = panic || !!st(26);
    $("#pedal").setAttribute("aria-pressed", pedal || held);
    $("#chord").classList.toggle("active", chord.length > 0);
    $("#missing").checked = !!st(39);
    put("#bytes", st(13).toLocaleString("en") + " bytes read");
    put("#voices", st(12) + " sample voice" + (st(12) === 1 ? "" : "s"));
    for (const [i, e] of all("#levels div").entries()) {
      e.style.setProperty("--amount", Math.min(100, Math.sqrt(levels[i] / 20000) * 100) + "%");
      levels[i] *= 0.64;
    }
    for (const e of all("[data-page]")) {
      e.setAttribute("aria-pressed", Number(e.dataset.page) === padNote(page === 14 ? 12 : page));
      e.disabled = panic || !!st(26);
    }
    for (let i = 0; i < 55; ++i) {
      const v = m._lamp(i);
      if (v !== lights[i]) {
        apc.receive(apc.ports.feedback, [v >> 16, (v >> 8) & 255, v & 255]);
        lights[i] = v;
      }
    }
    for (const [i, el] of pads.entries()) {
      const title = open
        ? i < 32
          ? name(i)
          : padNames[i - 32]
        : page === 12
          ? i === 12
            ? "Library"
            : i < 12
              ? pageNames[i]
              : ""
          : "";
      const cap = el.querySelector(".cap");
      const label =
        i < 32 && open
          ? title
            ? st(8) > 32
              ? String(st(7) + i + 1)
              : noExt(title)
                  .replace("Night Atlas", "Atlas")
                  .replace("Sessions", "Folder")
                  .replace("Unsupported", "Test")
                  .slice(0, 6)
            : ""
          : title;
      const visible = $("#labels").checked && !!label && !!(lights[i] & 255);
      el.toggleAttribute("data-caption", visible);
      el.toggleAttribute("data-dim", i < 32 && lights[i] >> 16 === 145);
      cap.dataset.caption = visible ? label : "";
      el.setAttribute("aria-label", title || "Pad " + padNote(i));
      el.title = title;
    }
    keys.forEach((key, i) =>
      key.toggleAttribute("data-chord", chord.includes(48 + apc.octave * 12 + i)),
    );
    directory(open, panic);
    drawOLED();
  }
  function choose(n) {
    if (st(0) !== 12) tap(98);
    tap(n);
  }
  for (const e of all("[data-page]")) e.onclick = () => choose(Number(e.dataset.page));
  for (const e of all("[data-tap]"))
    e.onclick = () => {
      if (e.id === "enter" && st(0) !== 14) choose(28);
      else tap(Number(e.dataset.tap));
    };
  $("#panic").onclick = () => {
    midi(1, 144, 98, 127);
    tap(81);
    midi(1, 128, 98);
    paint();
  };
  $("#program").onsubmit = (e) => {
    e.preventDefault();
    const bank = $("#bank").valueAsNumber;
    midi(0, 176, 0, bank >> 7);
    midi(0, 176, 32, bank & 127);
    midi(0, 192, $("#patch").valueAsNumber);
  };
  $("#pedal").onclick = () => {
    pedal = !pedal;
    midi(0, 176, 64, pedal || held ? 127 : 0);
    paint();
  };
  $("#chord").onclick = () => {
    releaseChord();
    chord = st(4) === 3 && st(40) === 2 ? [36, 42] : [62, 65, 69];
    endFrame = st(18) + 48000;
    for (const n of chord) midi(0, 144, n, 92);
    paint();
  };
  $("#slow").onchange = (e) => m._fault(0, e.target.checked ? 110000 : 34000);
  $("#missing").onchange = (e) => m._fault(1, Number(e.target.checked));
  $("#absent").onchange = (e) => m._fault(5, Number(e.target.checked));
  $("#focus").onclick = () => apc.focus({ preventScroll: true });
  // Mouse navigation must not steal a held computer or virtual key.
  document.addEventListener("mousedown", (e) => {
    if (document.activeElement === apc && e.target.closest("button, #items")) e.preventDefault();
  });
  for (const e of ["focusin", "focusout"])
    apc.addEventListener(e, () => {
      put("#focus", e === "focusin" ? "Keyboard active" : "Enable keyboard");
      $("#focus").classList.toggle("active", e === "focusin");
    });
  apc.addEventListener("midioutput", ({ detail }) => {
    const [s, a, b] = detail.bytes;
    if (!detail.cable && s === 176 && a === 64) {
      held = b >= 64;
      midi(0, s, a, pedal || held ? 127 : 0);
    } else midi(detail.cable, s, a, b);
    if (a === 81 && detail.cable) paint();
  });
  const reset = () => {
    apc.releaseAll();
    releaseChord();
    pedal = held = false;
    m._fault(7, 0);
    audio.clear();
    paint();
  };
  window.addEventListener("blur", reset);
  window.addEventListener("keydown", (e) => {
    if (e.key === "Escape") reset();
  });
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) reset();
  });
  const pump = audio.stream((n) => {
    if (chord.length && ((st(18) - endFrame) | 0) >= 0) releaseChord();
    const p = m._render(n * 64) / 2;
    const data = m.HEAP16.subarray(p, p + 128 * n);
    for (let i = 0; i < data.length; ++i) levels[i & 1] = Math.max(levels[i & 1], Math.abs(data[i]));
    return data;
  });
  choose(28);
  paint();
  setInterval(pump, 8);
  setInterval(paint, 50);
})().catch((err) => {
  document.querySelector("#status").textContent = "Player unavailable. Reload to try again.";
  console.error(err);
});
