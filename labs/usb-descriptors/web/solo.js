// The same Solo page and Fixed16 model as the build. No Web MIDI
// or USB client. The parent supplies an in-memory serial transport to START.
(async function () {
  const el = (id) => document.getElementById("solo-" + id);
  const number = (v) => v.toLocaleString("en-US");
  const caption = (s) => (el("meter").textContent = s);
  const response = await fetch("solo-sizes.json");
  if (!response.ok) throw Error("Build measurements unavailable");
  const results = await response.json();
  const boards = [...document.querySelectorAll("[data-chip]")];
  const builds = [
    ["stock", "Full Studio"],
    ["guard", "Studio + recovery"],
    ["both", "Studio + Solo"],
    ["solo", "Solo only"],
  ];
  function compare(chip) {
    const data = results[chip];
    boards.forEach((b) => b.setAttribute("aria-pressed", b.dataset.chip === chip));
    el("chip").textContent = (chip === "pico" ? "RP2040" : "RP2350") + " · flash / static RAM in bytes";
    el("bars").innerHTML = builds
      .map(([key, title]) => {
        const row = data[key];
        return (
          '<div class="solo-bar"><b>' +
          title +
          "</b><span>" +
          number(row.flash) +
          " / " +
          number(row.linkedRam) +
          '</span><i><em style="width:' +
          (row.flash / data.both.flash) * 100 +
          '%"></em></i></div>'
        );
      })
      .join("");
    const delta = data.total;
    el("delta").textContent =
      "Adding Solo and recovery costs " +
      number(delta.flash) +
      " B of flash and " +
      number(delta.linkedRam) +
      " B of RAM. Both stay linked when switching. Solo only is a separate size comparison.";
  }
  compare("pico");
  boards.forEach((b) => (b.onclick = () => compare(b.dataset.chip)));
  el("guide").onclick = (e) => {
    e.preventDefault();
    el("kit").scrollIntoView();
  };
  await new Promise((resolve, reject) => {
    const s = document.createElement("script");
    s.src = "solo-core.js";
    s.onload = resolve;
    s.onerror = () => reject(Error("The WASM model is missing"));
    document.head.append(s);
  });
  const wasm = await SoloModule();
  const ui = el("ui");
  const say = (s) => wasm.ccall("control88", "string", ["string"], [s + "\n"]);
  const peaks = new Uint16Array(160);
  const path = el("wave").querySelector("path");
  function plot() {
    const scale = 43 / Math.max(850, ...peaks);
    path.setAttribute(
      "d",
      Array.from(peaks, (v, i) => {
        const h = Math.max(0.65, v * scale);
        return "M" + (2 + 4 * i) + " " + (48 - h) + "v" + 2 * h;
      }).join(" "),
    );
  }
  function block(samples, offset) {
    const at = wasm._frame88() >> 1;
    samples.set(wasm.HEAP16.subarray(at, at + 48), offset);
    let peak = 0;
    for (let i = 0; i < 48; i++) peak = Math.max(peak, Math.abs(wasm.HEAP16[at + i]));
    return peak;
  }
  let live = false,
    previous = 0;
  function render(ms) {
    const samples = new Int16Array(48 * ms);
    let high = 0;
    for (let i = 0; i < ms; i++) high = Math.max(high, block(samples, i * 48));
    if (high) mmSound.pcm(samples, true);
    return high;
  }
  function refresh(t) {
    if (live && el("view").hidden) {
      say("mm.panic()");
      live = false;
      caption("Ready · try A S D F or capture the chord");
      return;
    }
    if (live) {
      const n = Math.min(60, Math.round(t - previous));
      const high = render(Math.max(0, n));
      peaks.copyWithin(0, 1);
      peaks[159] = high;
      plot();
      if (!Math.max(...peaks) && !say("status").includes("voices=0")) {
        caption("Level is zero · try raising it");
      } else if (!Math.max(...peaks)) {
        live = false;
        caption("Ready · try A S D F or capture the chord");
      }
    }
    previous = t;
    if (live) requestAnimationFrame(refresh);
  }
  function trace() {
    if (live) return;
    peaks.fill(0);
    caption("Live WASM samples · 48 kHz");
    mmSound.stop();
    live = true;
    previous = performance.now();
    requestAnimationFrame(refresh);
  }
  function selected() {
    const active = wasm._mode88() === 1;
    if (!active) mmSound.stop();
    el("phrase").disabled = !active;
    live = false;
    peaks.fill(0);
    plot();
    caption(
      active
        ? "Ready · try A S D F or capture the chord"
        : "Studio selected · start Solo to play again",
    );
  }
  ui.soloModel = {
    send(s) {
      const result = say(s);
      if (s.startsWith("profile ")) selected();
      else if (s.includes("panic")) {
        mmSound.stop();
        live = false;
        peaks.fill(0);
        plot();
      } else if (s !== "status" && (s.includes("mm.note") || !say("status").includes("voices=0"))) {
        trace();
        // Keep a short attack even when pointer down and up share a frame.
        if (s.includes("mm.note") && !s.endsWith(",0)")) peaks[159] = render(12);
      }
      return result;
    },
    drop() {
      wasm._detach88(0);
      mmSound.stop();
    },
  };
  ui.onload = () => {
    const frame = ui.contentDocument;
    const main = frame.querySelector("main");
    if (!main) return;
    new ResizeObserver(
      () => (ui.style.height = Math.ceil(main.getBoundingClientRect().height + 4) + "px"),
    ).observe(main);
    frame.getElementById("link").click();
  };
  ui.src = "solo.htm";
  el("phrase").onclick = () => {
    live = false;
    peaks.fill(0);
    // Render one deterministic second into memory, keeping the applied gain.
    say("mm.panic()");
    const samples = new Int16Array(48000);
    for (let i = 0; i < 1000; i++) {
      if (i === 32) for (const k of [60, 64, 67, 71]) wasm._midi88(9, 144, k, 98);
      if (i === 160) wasm._midi88(11, 176, 64, 127);
      if (i === 240) for (const k of [60, 64, 67, 71]) wasm._midi88(8, 128, k, 0);
      if (i === 400) wasm._midi88(11, 176, 64, 0);
      if (i === 650) wasm._midi88(9, 144, 72, 110);
      if (i === 740) wasm._midi88(8, 128, 72, 0);
      const ix = Math.floor((i * peaks.length) / 1000);
      peaks[ix] = Math.max(peaks[ix], block(samples, i * 48));
    }
    plot();
    mmSound.pcm(samples);
    caption("48,000 mono frames · 1 second · peak " + number(Math.max(...peaks)));
  };
  plot();
})().catch((e) => {
  document.getElementById("solo-meter").textContent = e.message;
});
