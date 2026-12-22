"use strict";
(async function () {
  const $ = (id) => document.getElementById(id);
  const a = await MotionLab();
  const read = (id) => a._readState(id) >>> 0;
  const show = (id, value) => {
    if ($(id).textContent !== String(value)) $(id).textContent = value;
  };
  const cues = [
    [0, "Learn", "Turn K1 and K6 over phrase A. The dots show the last change in each step."],
    [192000, "Replay", "The same two curves move over phrase D. Reed starts on A4 instead of D4."],
    [
      384000,
      "Reverse",
      "Send begins at 19. The knobs move backwards while the melody still runs forwards.",
    ],
    [
      600000,
      "Take over",
      "One K1 click moves Tone from 41 to 44. It skips the scheduled 74. Send still follows the take.",
    ],
    [
      806400,
      "Disconnect",
      "The editor is gone. Tone holds at 44 and Send stays at 106 until its next dot. D4 rings on.",
    ],
    [960000, "Continue", "The old Send loop is back for two full bars. Tone stays in your hand at 44."],
    [
      1152000,
      "Recall",
      "Both knobs follow the original take again. The band still has no editor attached.",
    ],
  ];
  const loop = 192000,
    end = loop * 7;
  const range = Array.from({ length: 32 }, (_, i) => i);
  const colors = ["#d0f882", "#ffaf74"];
  const note = (n) =>
    ["C", "C♯", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B"][n % 12] +
    (Math.floor(n / 12) - 1);
  let mode = 0,
    running = false,
    paused = false,
    finished = false;
  let timer = 0,
    origin = 0,
    painted = "",
    held = false;
  // One dot per stored change. The faint lane underneath a draft is the
  // committed clip. A manual lane stays visible for comparison.
  function path(lane, layer, opacity, backwards) {
    const color = colors[lane];
    let d = "",
      dots = "",
      first = 0;
    for (const i of range) {
      const v = a._cell(lane, backwards ? 31 - i : i, layer);
      if (v < 0) continue;
      const x = 30 * i + 15,
        y = lane * 114 + 98 - Math.round((82 * v) / 127);
      if (!d) first = x;
      d += d ? " H" + x + " V" + y : "M" + x + " " + y;
      dots +=
        '<circle cx="' +
        x +
        '" cy="' +
        y +
        '" r="5"><title>Step ' +
        (i + 1) +
        " · " +
        v +
        "</title></circle>";
    }
    if (!d) return "";
    d += " H960";
    return (
      '<g fill="' +
      color +
      '" opacity="' +
      opacity +
      '"><path opacity=".095" d="' +
      d +
      " V" +
      (lane * 114 + 112) +
      " H" +
      first +
      'Z"/><path d="' +
      d +
      '" stroke="' +
      color +
      '" stroke-width="2.2" fill="none" vector-effect="non-scaling-stroke"/>' +
      dots +
      "</g>"
    );
  }
  function chart(frame, preview) {
    const step = Math.floor(frame / 6000) % 32;
    const writing = read(5),
      reverse = read(4),
      lanes = read(3),
      phrase = "ABCD"[read(10)];
    const fingerprint = [
      mode,
      preview,
      writing,
      reverse,
      lanes,
      phrase,
      read(6),
      read(13),
      read(16),
    ].join(",");
    if (fingerprint !== painted) {
      painted = fingerprint;
      let shapes = "",
        keys = "";
      for (const lane of [0, 1]) {
        const opacity = preview ? 1 : writing ? 0.24 : lanes & (1 << lane) ? 1 : 0.28;
        shapes += path(lane, 0, opacity, reverse);
        if (writing && !preview) shapes += path(lane, 1, 1, false);
      }
      $("curves").innerHTML = shapes;
      const melody = range.map((i) => a._note(i));
      for (const [i, pitch] of melody.entries()) {
        if (pitch < 0) continue;
        const y = 281 - (pitch - 60) * 2;
        keys +=
          '<rect fill="#99d9ff" x="' +
          (30 * i + 4) +
          '" y="' +
          y +
          '" rx="3" width="22" height="9"><title>Step ' +
          (i + 1) +
          " · " +
          note(pitch) +
          "</title></rect>";
      }
      $("notes").innerHTML = keys;
      $("chart").setAttribute(
        "aria-label",
        "Reed " +
          phrase +
          " · " +
          melody
            .filter((n) => n >= 0)
            .map(note)
            .join(" ") +
          " · " +
          (reverse ? "Reversed" : "Forward") +
          " two-bar automation",
      );
      show("phrase", "Reed " + phrase);
      show("first", note(melody[0]) + " first");
    }
    $("cursor").setAttribute("x", step * 30);
    $("needle").setAttribute("transform", "translate(" + (frame % loop) / 200 + " 0)");
    show("step", String(step + 1).padStart(2, "0") + " / 32");
    for (const [i, name] of ["tone", "send"].entries()) {
      const value = preview ? a._cell(i, 0, 0) : read(i + 1);
      show(name, value);
      const point = $("actual" + i);
      point.setAttribute("visibility", preview ? "hidden" : "visible");
      point.setAttribute("cx", 30 * step + 15);
      point.setAttribute("cy", 114 * i + 98 - Math.round((82 * value) / 127));
      show(
        name + "Mode",
        preview ? "Example" : writing ? "Recording" : lanes & (1 << i) ? "Auto" : "Manual",
      );
      const slider = $(i ? "k6" : "k1");
      if (slider.valueAsNumber !== value) slider.value = value;
    }
  }
  function storyText(frame, section) {
    if (finished) return "288 attacks in 28 seconds. Try your own take with Record 2 bars.";
    if (section === 3 && frame < cues[3][0])
      return "Back to forward motion. K1 is about to take over on step five.";
    if (section === 4) {
      if (read(7))
        return "A new Send draft is open. A local player adds D4 and holds it with the pedal.";
      if (frame >= 840000)
        return "The pedal lifts. D4 releases locally and the previous Send lane keeps moving.";
      if (frame >= 816000) return "The original take moved Send to 123. The pedal still holds D4.";
    }
    return cues[section][2];
  }
  function liveText() {
    if (read(5))
      return "Move both sliders now. D will answer after four seconds. Disconnect to abandon this draft.";
    if (!read(7))
      return "The editor left. The saved clip is safe. The local controls and pedal still work.";
    if (mode === 1 && !read(13)) return "No changes recorded. Phrase D is playing the previous take.";
    if (read(3) !== 3)
      return "You own the dimmed lane. Choose Recall both to rejoin the curves on their next dots.";
    return "Move a slider to take over. One click is one encoder detent. Try Reverse to flip both curves.";
  }
  function draw() {
    const frame = Math.max(0, read(0) - 48);
    const preview = !running && !paused && !finished;
    const section = Math.floor(frame / loop);
    const draft = read(5),
      connected = read(7);
    const file = read(16) ? "Your take " + read(16) : "Example clip";
    chart(frame, preview);
    show("file", file);
    show("direction", read(4) ? "Reverse" : "Forward");
    show("link", connected ? "Editor connected" : "Editor offline");
    show("pedal", read(8) ? "D4 sustained" : read(17) ? "Pedal down" : "Pedal up");
    $("link").dataset.away = String(!connected);
    $("pedal").dataset.down = String(!!read(17));
    show(
      "bank",
      preview
        ? "64-byte clip"
        : draft
          ? "Draft · " + read(13) + " changes"
          : mode
            ? file
            : "Saved take 1",
    );
    show(
      "title",
      preview
        ? "Follow the take"
        : mode
          ? draft
            ? "Recording A"
            : "Loop " + "ABCD"[read(10)]
          : finished
            ? "Guide complete"
            : cues[section][1],
    );
    show(
      "time",
      mode
        ? draft
          ? ((loop - read(0)) / 48000).toFixed(1) + " s left"
          : "120 BPM"
        : (read(0) / 48000).toFixed(1) + " / 28 s",
    );
    show(
      "notice",
      preview
        ? "Play the whole performance or pick a moment to inspect. Choose Record 2 bars to try it yourself."
        : mode
          ? liveText()
          : storyText(frame, section),
    );
    $("cues").hidden = !!mode;
    $("hands").hidden = !mode;
    document.body.classList.toggle("live", !!mode);
    Array.from($("cues").children).forEach((el, i) =>
      el.setAttribute("aria-current", !preview && section === i ? "step" : "false"),
    );
    show("play", running && !mode ? "Ⅱ  Pause" : paused ? "▶  Resume" : "▶  Play 28 s");
    $("stop").disabled = !(running || paused || finished);
    $("reset").disabled = !read(16) || running || paused;
    $("reverse").disabled = $("recall").disabled = !!draft;
    $("reverse").setAttribute("aria-pressed", String(!!read(4)));
    $("hold").setAttribute("aria-pressed", String(held));
    $("detach").disabled = !connected;
    show("hold", held ? "Release D4" : "Sustain D4");
    show("detach", connected ? "Disconnect editor" : "Disconnected");
  }
  function pump() {
    if (!running) return;
    const now = performance.now(),
      cursor = read(0) / 48;
    if (now - origin > cursor + 120) origin = now - cursor;
    const goal = Math.min(mode ? Infinity : end / 48, Math.floor(now - origin) + 42);
    let need = goal - cursor;
    while (need > 0) {
      const count = Math.min(25, need);
      const base = a._chunk(count) / 2;
      if (!base) throw Error("Render outside player range");
      if (LabSound.enabled) {
        const left = new Float32Array(count * 48),
          right = new Float32Array(count * 48);
        for (let i = 0; i < left.length; i++) {
          left[i] = a.HEAP16[base + 2 * i] / 32768;
          right[i] = a.HEAP16[base + 2 * i + 1] / 32768;
        }
        LabSound.pcm(left, right);
      }
      need -= count;
    }
    if (!mode && read(0) === end) {
      running = false;
      finished = true;
      draw();
      a._stopNow();
      return;
    }
    draw();
    timer = setTimeout(pump, 16);
  }
  function pause() {
    clearTimeout(timer);
    LabSound.stop();
    running = false;
    paused = true;
  }
  function reset() {
    pause();
    a._stopNow();
    paused = finished = held = false;
    mode = 0;
    painted = "";
  }
  function stop() {
    reset();
    a._start(0);
    draw();
    a._stopNow();
  }
  function play(kind) {
    if (!paused || kind !== 0) {
      reset();
      mode = kind;
      a._start(kind);
    }
    running = true;
    paused = false;
    origin = performance.now() - read(0) / 48;
    pump();
    if (mode && $("hands").getBoundingClientRect().bottom > innerHeight) {
      const offset = document.querySelector("header").offsetHeight + 8;
      const top = document.querySelector(".deck").getBoundingClientRect().top - offset;
      window.scrollBy(0, top);
    }
  }
  for (const [frame, label] of cues) {
    const button = document.createElement("button");
    button.innerHTML = "<span>" + (frame / 48000).toFixed(1) + " s</span>" + label;
    button.onclick = () => {
      reset();
      a._rehearse(frame);
      paused = true;
      draw();
    };
    $("cues").append(button);
  }
  $("play").onclick = () => {
    if (running && !mode) {
      pause();
      draw();
    } else play(0);
  };
  $("learn").onclick = () => play(1);
  $("loopD").onclick = () => play(2);
  $("loopA").onclick = () => play(3);
  $("stop").onclick = $("guide").onclick = stop;
  function command(id, v) {
    if (!mode || !running) return;
    a._command(id, v);
    draw();
  }
  for (const [id, k] of [1, 6].entries()) {
    $("inc" + k).onclick = () => command(id, 1);
    $("dec" + k).onclick = () => command(id, -1);
    $("k" + k).oninput = (e) => {
      const delta = e.target.valueAsNumber - read(id + 1);
      const turns = Math.sign(delta) * Math.max(1, Math.round(Math.abs(delta) / 3));
      command(id, turns);
    };
  }
  $("reverse").onclick = () => command(2, 1 - read(4));
  $("recall").onclick = () => command(3, 0);
  $("detach").onclick = () => command(4, 0);
  $("hold").onclick = () => {
    held = !held;
    command(5, +held);
  };
  $("save").onclick = () => {
    const bytes = a.HEAPU8.slice(a._download(), a._download() + 64);
    const url = URL.createObjectURL(new Blob([bytes], { type: "application/octet-stream" }));
    const link = document.createElement("a");
    link.href = url;
    link.download = "afterglow-motion.bin";
    link.click();
    setTimeout(() => URL.revokeObjectURL(url), 2000);
  };
  $("reset").onclick = () => {
    a._restoreClip();
    stop();
  };
  for (const id of ["play", "learn", "loopD", "loopA", "save"]) $(id).disabled = false;
  window.addEventListener("keydown", (event) => {
    if (event.key === "Escape") stop();
  });
  window.addEventListener("pagehide", stop);
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) stop();
  });
  stop();
})().catch((error) => {
  document.getElementById("notice").textContent =
    "The Afterglow player could not start. Reload this page to retry.";
  console.error(error);
});
