"use strict";

// Keyboard events travel through ALSA RawMIDI. The browser only plays samples
// returned by the real USB capture endpoint.
const studio = (() => {
  const toggles = [$("synth"), $("robot"), $("reverb")];
  const held = new Map(),
    bindings = new Map(),
    buttons = [];
  let previous = null,
    listener = null,
    notes = Promise.resolve(),
    selected = 1;
  function setup(info) {
    previous = null;
    $("instant").textContent = "Measuring both cores…";
    $("cable").replaceChildren(
      ...Array.from(
        { length: info.ports.length },
        (_, i) =>
          new Option(
            "MIDI " +
              (i + 1) +
              " · " +
              (info.ports[i]?.split(info.product + " ").at(-1) || "Cable " + (i + 1)),
            i + 1,
          ),
      ),
    );
  }
  function loadBars(values, caption) {
    return (
      values
        .map(
          (value, i) =>
            '<div><div class="between"><b>Core ' +
            i +
            (i ? " · Audio" : " · USB") +
            "</b><span>" +
            value.toFixed(1) +
            '%</span></div><div class="track"><i style="width:' +
            Math.min(100, value) +
            '%"></i></div></div>',
        )
        .join("") +
      "<span>" +
      caption +
      "</span>"
    );
  }
  function currentLoad(s) {
    if (!previous || s.core0[1] < previous.core0[1] || s.core1[1] < previous.core1[1]) {
      previous = s;
      return;
    }
    const dt = s.core0[1] - previous.core0[1];
    if (dt < 200000) return;
    const busy = ["core0", "core1"].map((id) => {
      const current = s[id],
        last = previous[id];
      return Math.max(0, (100 * (current[0] - last[0])) / Math.max(1, current[1] - last[1]));
    });
    $("instant").innerHTML = loadBars(busy, "Last " + (dt / 1e6).toFixed(1) + " s");
    previous = s;
  }
  function update(s) {
    const available = !!s.studio && s.channels === 4;
    $("studio").hidden = !available;
    $("older").hidden = available || !!s.engine;
    $("engine").hidden = !s.engine;
    if (s.engine) {
      const [armed, ready, events, faults] = s.engine;
      $("arm").disabled = !ready;
      $("arm").textContent = armed ? "Stop engine" : "Start engine";
      $("engine-status").textContent = ready
        ? (armed ? "Running" : "Idle") +
          " · " +
          number(events) +
          " MIDI events · " +
          number(faults) +
          " faults"
        : "Engine init failed";
    }
    if (!available) return;
    currentLoad(s);
    const [mask, cable, active, peak, events] = s.studio;
    selected = cable;
    $("cable").value = String(cable);
    toggles.forEach((v, i) => (v.checked = !!(mask & (1 << i))));
    for (const b of buttons) b.disabled = !(mask & 1);
    $("phrase").disabled = !(mask & 6) || !!(s.streams & 2);
    $("voices").textContent = active + " / 6 voices · Peak " + peak + " · " + number(events) + " events";
    $("listen").textContent = listener ? "Stop listening" : mask ? "Listen ▶" : "Start & listen";
    $("record").disabled = $("run").disabled = !!listener;
    $("listen-hint").textContent = listener
      ? "Monitoring USB capture. Play with A–K, hold a chord or try the voice sample. Stop listening before recording."
      : mask
        ? "Play via USB or the keys above. Listen here or monitor in your DAW. Tone switches override individual returns."
        : "Start & listen enables all three and plays the Pico’s return. For DAW use, enable individual switches and monitor there.";
  }
  function note(id, button, pitches) {
    if (button.disabled || held.has(id)) return;
    const entry = { button, pitches, cable: selected };
    held.set(id, entry);
    button.classList.add("playing");
    send(entry, true);
  }
  function send({ cable, pitches }, on) {
    notes = notes
      .then(() => api("note", { cable, pitches, on }))
      .catch((e) => {
        if (board) showError(e.message);
      });
  }
  function release(id) {
    const entry = held.get(id);
    if (!entry) return;
    held.delete(id);
    entry.button.classList.remove("playing");
    send(entry, false);
  }
  function releaseAll() {
    for (const id of held.keys()) release(id);
  }
  function bind(b, pitches) {
    buttons.push(b);
    b.onpointerdown = (e) => {
      if (e.button !== 0 || b.disabled) return;
      b.setPointerCapture(e.pointerId);
      note(e.pointerId, b, pitches);
    };
    b.onlostpointercapture = b.onpointercancel = b.onpointerup = (e) => release(e.pointerId);
    b.onkeydown = (e) => {
      if (e.key === " " || e.key === "Enter") {
        e.preventDefault();
        note(b, b, pitches);
      }
    };
    b.onkeyup = () => release(b);
    b.onblur = () => release(b);
  }
  const shortcuts = "awsedftgyhujk";
  let white = 0;
  for (let n = 48; n <= 72; n++) {
    const b = document.createElement("button");
    const pitch =
      ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"][n % 12] +
      (Math.floor(n / 12) - 1);
    const black = pitch.includes("♯");
    b.className = black ? "black" : "white";
    if (n < 60) b.classList.add("bass");
    b.setAttribute("aria-label", "Play " + pitch);
    b.style.setProperty("--pos", white);
    if (!black) white++;
    if (n >= 60) {
      const shortcut = shortcuts[n - 60];
      b.textContent = shortcut.toUpperCase();
      bindings.set(shortcut, { b, n });
    } else if (n === 48) b.textContent = "C3";
    $("piano").append(b);
    bind(b, [n]);
  }
  bind($("chord"), [48, 55, 59, 64, 69, 74]);
  document.addEventListener("keydown", (e) => {
    const key = e.key.toLowerCase(),
      binding = bindings.get(key);
    if (
      !binding ||
      !board ||
      page !== "bench" ||
      $("online").inert ||
      $("studio").hidden ||
      e.repeat ||
      e.ctrlKey ||
      e.metaKey ||
      e.altKey ||
      /INPUT|SELECT|TEXTAREA/.test(e.target.tagName)
    )
      return;
    note(key, binding.b, [binding.n]);
  });
  document.addEventListener("keyup", (e) => release(e.key.toLowerCase()));
  window.addEventListener("blur", releaseAll);
  window.addEventListener("pagehide", stop);
  async function patch(mask) {
    releaseAll();
    await notes;
    const s = await api("command", { command: "patch " + mask + " " + $("cable").value });
    displayStatus(s);
  }
  for (const control of [...toggles, $("cable")])
    control.onchange = () =>
      task(() => patch(toggles.reduce((m, b, i) => m | (Number(b.checked) << i), 0)));
  $("phrase").onclick = () =>
    task(async () => {
      await api("phrase");
      $("phrase").disabled = true;
    });

  function stopMonitor() {
    if (!listener) return;
    listener.abort.abort();
    listener.context.close();
    listener = null;
    if (telemetry) update(telemetry);
  }
  function stop() {
    releaseAll();
    stopMonitor();
  }
  async function monitor(session) {
    const { context, abort } = session;
    const response = await fetch("/api", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ action: "listen" }),
      signal: abort.signal,
    });
    if (!response.ok) throw Error((await response.json()).error);
    const reader = response.body.getReader();
    let at = 0,
      rest = new Uint8Array();
    while (session === listener) {
      const { done, value } = await reader.read();
      if (done) throw Error("USB monitor stopped");
      const bytes = new Uint8Array(rest.length + value.length);
      bytes.set(rest);
      bytes.set(value, rest.length);
      // ALSA sends four interleaved little-endian 16-bit words per frame.
      const size = Math.floor(bytes.length / 8);
      rest = bytes.slice(size * 8);
      if (!size) continue;
      const view = new DataView(bytes.buffer);
      const buffer = context.createBuffer(1, size, 48000);
      const dest = buffer.getChannelData(0);
      const bus = $("return").value;
      for (let j = 0; j < size; j++) {
        const sample =
          bus === "mix"
            ? view.getInt16(j * 8, true) + view.getInt16(j * 8 + 4, true)
            : view.getInt16(j * 8 + 2 * Number(bus), true);
        dest[j] = (sample * 0.4) / 32768;
      }
      if (at < context.currentTime || at > context.currentTime + 0.25) at = context.currentTime + 0.05;
      const src = context.createBufferSource();
      src.buffer = buffer;
      src.connect(context.destination);
      src.start(at);
      at += buffer.duration;
    }
  }
  $("listen").onclick = () =>
    task(async () => {
      if (listener) return stopMonitor();
      const context = new AudioContext({ latencyHint: "interactive" });
      try {
        await context.resume();
        if (!telemetry.studio[0]) {
          await api("command", { command: "tones 0" });
          await patch(7);
        }
        const session = (listener = { context, abort: new AbortController() });
        update(telemetry);
        monitor(session).catch((e) => {
          if (listener === session) {
            stopMonitor();
            showError(e.message);
          }
        });
      } catch (e) {
        await context.close();
        throw e;
      }
    });

  async function results() {
    const target = $("studio-results");
    if (!target.hidden) return;
    const response = await fetch("/studio.json");
    if (!response.ok) return;
    const { trials } = await response.json();
    const full = trials.at(-1),
      pico = full.pico;
    const rows = trials
      .map((t) => {
        const labels = [
          "Duplex",
          t.voices + "-voice Keys",
          "Robot voice",
          "",
          "Reverb",
          "",
          "Robot + reverb",
          "Six voices + both effects",
        ];
        return tableRow(
          labels[t.mask],
          t.avg[0].toFixed(2) + "%",
          t.avg[1].toFixed(2) + "%",
          t.peak[1].toFixed(1) + "%",
          t.pico.maxBlockUs + " µs",
          t.passed ? "Clean" : "Review",
        );
      })
      .join("");
    target.innerHTML =
      '<section class="panel"><p class="eyebrow">Real DSP / Saved USB capture</p><h2>Six voices + Robot voice + reverb</h2>' +
      '<p class="hint">' +
      full.seconds +
      " seconds · " +
      number(full.audio.pitchesChecked) +
      " pitches checked · " +
      pico.miss +
      " missed blocks · " +
      pico.drops +
      " MIDI drops · " +
      pico.late +
      " long USB gaps</p>" +
      '<div class="loads">' +
      loadBars(full.avg, full.seconds + " s average") +
      "</div>" +
      '<div class="actions solos"><button id="solo-keys">▶ Keys</button><button id="solo-wet">▶ Processed voice</button><button id="solo-dry">▶ Dry voice</button><a href="/studio.wav" download>WAV ↓</a></div>' +
      '<div class="scroll"><table><thead><tr><th>Duplex workload</th><th>USB avg</th><th>Audio avg</th><th>Audio peak</th><th>Worst block</th><th>Checks</th></tr></thead><tbody>' +
      rows +
      '</tbody></table></div></section><div class="previous between"><h2>Earlier USB baseline · synthetic load</h2><div class="actions"><a href="/results.json" download>Baseline data ↓</a><a href="/miniMIDI-rp2040-4x4.uf2" download>Baseline UF2 ↓</a></div></div>';
    ["keys", "wet", "dry"].forEach(
      (name, i) =>
        ($("solo-" + name).onclick = () =>
          solo([0, 2, 3][i], "/studio.wav").catch((e) => showError(e.message))),
    );
    target.hidden = false;
  }
  return { update, setup, stop, results };
})();
