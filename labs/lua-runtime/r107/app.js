"use strict";
(async function () {
  const $ = (id) => document.getElementById(id);
  const title = ["Kit", "Bass", "Reed", "Pad", "Lead", "Bell"];
  const colors = ["#ffa96f", "#d0f882", "#ffdb76", "#99dccf", "#bba9fa", "#f7a8c0"];
  const labels = ["Call", "Carry", "Answer", "Return"];
  const scenes = Array.from(document.querySelectorAll(".scenes button"));
  const letters = "ABCDE";
  const set = (id, on) => $(id).setAttribute("aria-pressed", String(on));
  const engine = await Afterglow();
  const { _meter: read, _head: head, _cell: cell } = engine;
  let second = true,
    samples = true,
    blank = false,
    running = false,
    free = false;
  let origin = 0,
    timer = null,
    lastCue = "",
    key = false,
    pedal = false;
  const rows = new Map();
  function note(n) {
    return (
      ["C", "C♯", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B"][n % 12] +
      (Math.floor(n / 12) - 1)
    );
  }
  function status(message) {
    if ($("notice").textContent !== message) $("notice").textContent = message;
  }
  function newGrid() {
    rows.clear();
    $("grid").replaceChildren();
    for (const t of [0, 1, 2, 3, second ? 5 : 4]) {
      const row = document.createElement("div");
      row.className = "track";
      row.id = "track" + t;
      row.style.setProperty("--color", colors[t]);
      row.innerHTML =
        "<strong>" + title[t] + "<small></small></strong>" + '<div class="box"></div>'.repeat(32);
      $("grid").append(row);
      rows.set(t, { row, boxes: Array.from(row.querySelectorAll(".box")), step: -1, slot: null });
    }
  }
  function paintClip(t, track, slot) {
    const { row, boxes } = track;
    track.slot = slot;
    row.querySelector("small").textContent = letters[slot] || "–";
    row.classList.toggle("off", slot < 0);
    row.dataset.scene = letters[slot] || "off";
    boxes.forEach((box, k) => {
      box.replaceChildren();
      const names = [];
      for (let lane = 0; lane < (t ? 1 : 4); lane++) {
        const packed = cell(t, slot, k, lane);
        if (!packed) continue;
        const vel = packed >> 8,
          key = packed & 127;
        const name = t
          ? note(key)
          : ["Kick", "Snare", "Hat", "Rim", "Tom", "Bell", "Wood", "Crash"][(key - 36) & 7];
        names.push(name + " · " + vel);
        const ink = document.createElement("span");
        ink.style.opacity = 0.43 + (vel * 0.57) / 127;
        if (t) ink.textContent = name;
        box.append(ink);
      }
      box.title =
        title[t] + " · Step " + (k + 1) + " · " + (slot < 0 ? "Stopped" : names.join(" + ") || "Rest");
    });
  }
  function controls() {
    for (const id of ["stock", "after", "flash", "synth", "play", "live"]) $(id).disabled = running;
    for (const id of ["cut", "blank"]) $(id).disabled = running || !second;
    $("stop").disabled = !running;
    $("hands").hidden = !free;
    $("arrange").hidden = free;
    for (const button of scenes) button.disabled = !free;
    set("stock", !second);
    set("after", second);
    set("cut", !second || !blank);
    set("blank", second && blank);
    set("flash", samples);
    set("synth", !samples);
    $("bankText").textContent = samples
      ? "Reed, Bell and Kit use short sampled attacks."
      : "The same score plays with synthesis alone.";
    $("compare").textContent = !second
      ? "Stock uses its original two Clip Stops."
      : blank
        ? "Blank clips keep the previous groove playing."
        : "Clip Stop leaves space for Pad and Bell.";
  }
  function draw() {
    const frame = read(0) >>> 0;
    const step = free ? read(8) : Math.min(127, Math.floor(frame / 6000));
    const section = Math.floor(step / 32);
    let queued = -1;
    const tracks = [];
    for (const [t, track] of rows) {
      const slot = head(t, 0),
        pending = head(t, 1);
      if (slot !== track.slot) paintClip(t, track, slot);
      const k = running && slot >= 0 ? head(t, 2) % 32 : -1;
      if (track.step !== k) {
        track.boxes[track.step]?.classList.remove("now");
        track.boxes[k]?.classList.add("now");
        track.step = k;
      }
      if (pending >= 0) queued = pending;
      tracks.push(title[t] + " " + (letters[slot] || "stopped"));
    }
    const label = tracks.join(", ");
    if ($("grid").getAttribute("aria-label") !== label) $("grid").setAttribute("aria-label", label);
    const active = free ? head(3, 0) : section;
    scenes.forEach((button, index) => {
      button.setAttribute("aria-current", String(index === active));
      button.classList.toggle("queued", free && index === queued);
      const amount = free
        ? index === active
          ? (head(3, 2) % 32) / 32
          : 0
        : Math.min(1, Math.max(0, frame / 192000 - index));
      button.style.setProperty("--progress", String(amount));
    });
    $("bar").textContent =
      "Bar " + (Math.floor(step / 16) + 1) + (free ? " · " + ((Math.floor(step / 4) % 4) + 1) : " / 8");
    $("count").textContent = read(1) + " attacks";
    $("clock").textContent = (free ? read(6) : 120) + " BPM · " + (free ? "LIVE" : "4/4");
    if (free) {
      for (const [t, id] of ["kit", "bass"].entries()) {
        const pending = head(t, 1),
          off = head(t, 0) < 0;
        $(id).textContent = (pending !== -3 ? "Undo " : off ? "Start " : "Stop ") + title[t];
        set(id, off || pending === -2);
      }
      const s = read(9);
      const stopping = [0, 1].filter((t) => head(t, 1) === -2).map((t) => title[t]);
      status(
        stopping.length
          ? stopping.join(" and ") + " stop on the next bar"
          : queued >= 0
            ? "Scene " + letters[queued] + " on the next bar"
            : s === 2
              ? "Pedal holds D4"
              : s === 1
                ? "Holding D4 on Reed"
                : lastCue || "Choose a scene above.",
      );
    } else if (running) {
      status(
        !second
          ? ["Stock · Four kick levels", "Stock · Full band", "Kit and Bass stop", "The band returns"][
              section
            ]
          : frame >= 168000 && frame < 228000
            ? frame < 204000
              ? "Hold D4 across the change"
              : "The pedal is holding D4"
            : [
                "Reed calls over D minor",
                "B keeps the Reed phrase from A",
                blank ? "Blank clips · the groove continues" : "Kit and Bass out · Bell answers",
                "Kit and Bass return on A",
              ][section],
      );
    }
  }
  function ready() {
    if (engine._loadSet(+second, +samples) !== +second) throw Error("Set selection failed");
    key = pedal = false;
    lastCue = "";
    set("d4", false);
    set("pedal", false);
    $("d4").textContent = "Hold D4";
    scenes.forEach((b, i) => {
      b.querySelector("span").textContent = second ? labels[i] : ["Kit", "Reed", "Break", "Band"][i];
      b.querySelector("em").hidden = !second;
    });
    newGrid();
    controls();
    draw();
    status(
      second ? "Choose the break below or play live." : "Original factory song · eight-bar performance",
    );
  }
  function finish(done = false) {
    if (!running) return;
    const wasFree = free;
    running = free = false;
    clearTimeout(timer);
    if (!done) LabSound.stop();
    if (done) engine._chunk(1);
    else engine._stopSet();
    for (const el of document.querySelectorAll(".now,.queued")) el.classList.remove("now", "queued");
    controls();
    if (done) {
      const n = read(2);
      status("Finished · " + n + " Kit and Bass attacks in bars 5–6");
      $("compare").textContent = n
        ? "The groove continued for " + n + " attacks."
        : "Zero new Kit or Bass attacks in the break.";
    } else {
      status(wasFree ? "Live set stopped." : "Stopped. Play from the top.");
      $("clock").textContent = "120 BPM · 4/4";
    }
  }
  function pump() {
    if (!running) return;
    const now = performance.now();
    const cursor = read(0) / 48;
    // Render short packets. A sleeping tab never needs to catch up a whole song.
    if (now - origin > cursor + 120) origin = now - cursor;
    const goal = Math.min(free ? Infinity : 16000, Math.floor(now - origin) + 45);
    let need = goal - cursor;
    while (need > 0) {
      const blocks = Math.min(25, need);
      const base = engine._chunk(blocks) / 2;
      if (LabSound.enabled) {
        const left = new Float32Array(blocks * 48),
          right = new Float32Array(left.length);
        for (let i = 0; i < left.length; i++) {
          left[i] = engine.HEAP16[base + i * 2] / 32768;
          right[i] = engine.HEAP16[base + i * 2 + 1] / 32768;
        }
        LabSound.pcm(left, right);
      }
      need -= blocks;
    }
    draw();
    if (!free && read(0) === 768000) finish(true);
    else timer = setTimeout(pump, 16);
  }
  function start(manual) {
    if (running) return;
    LabSound.stop();
    ready();
    free = manual;
    running = true;
    engine._playSet(free ? 4 : !second ? 0 : blank ? 3 : 1);
    controls();
    if (free)
      scenes.forEach((b, i) => {
        b.querySelector("span").textContent = second ? labels[i] : "Scene " + letters[i];
      });
    origin = performance.now();
    pump();
  }
  $("play").onclick = () => start(false);
  $("live").onclick = () => start(true);
  $("stop").onclick = () => finish();
  $("stock").onclick = () => {
    second = false;
    ready();
  };
  $("after").onclick = () => {
    second = true;
    ready();
  };
  $("flash").onclick = () => {
    samples = true;
    ready();
  };
  $("synth").onclick = () => {
    samples = false;
    ready();
  };
  $("cut").onclick = () => {
    blank = false;
    ready();
  };
  $("blank").onclick = () => {
    blank = true;
    ready();
  };
  scenes.forEach(
    (button, i) =>
      (button.onclick = () => {
        if (!free) return;
        engine._gesture(i, 1);
        lastCue = "Scene " + letters[i] + " · blank parts keep playing";
        draw();
      }),
  );
  for (const [i, id] of ["kit", "bass"].entries())
    $(id).onclick = () => {
      engine._gesture(4 + i, 1);
      lastCue = head(i, 1) === -3 ? title[i] + " change cancelled" : "";
      draw();
    };
  $("d4").onclick = () => {
    key = !key;
    engine._gesture(6, +key);
    set("d4", key);
    $("d4").textContent = key ? "Release D4" : "Hold D4";
    lastCue = "D4 released";
  };
  $("pedal").onclick = () => {
    pedal = !pedal;
    engine._gesture(7, +pedal);
    set("pedal", pedal);
    lastCue = pedal ? "Pedal down" : "Pedal up";
  };
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) finish();
  });
  window.addEventListener("pagehide", () => finish());
  document.addEventListener("keydown", (event) => {
    if (event.key === "Escape") finish();
  });
  ready();
})().catch((err) => {
  document.getElementById("notice").textContent = "Couldn’t load the player. Reload to try again.";
  console.error(err);
});
