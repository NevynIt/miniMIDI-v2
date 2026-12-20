// Browser-only workbench. No Web MIDI access or hardware transport.
(async () => {
  "use strict";
  const $ = (sel) => document.querySelector(sel);
  const text = (node, value) => {
    if (node.textContent !== value) node.textContent = value;
  };
  const pressed = (node, v) => {
    if (node.getAttribute("aria-pressed") !== String(!!v)) node.setAttribute("aria-pressed", !!v);
  };
  if (location.protocol !== "file:") $(".brand").hidden = $("#origin").hidden = false;
  const device = document.createElement("apc-key-25"),
    root = device.shadowRoot;
  const pads = [...root.querySelectorAll(".pad")].map((b) => {
    const cap = b.appendChild(document.createElement("span"));
    cap.className = "caption";
    return { b, cap, original: b.getAttribute("aria-label") };
  });
  const knobs = [...root.querySelectorAll(".knob .legend")];
  const tracks = [...root.querySelectorAll(".track")];
  const css = document.createElement("style");
  css.textContent = `
    .caption{position:absolute;inset:0;display:grid;place-content:center;font:700 1.05cqw/1.12 Arial,sans-serif;letter-spacing:0;white-space:pre;text-transform:none;color:#101a22}
    .caption.inverse{color:white;text-shadow:0 1px 3px #111,0 0 2px #111}
    .caption.letter{font-size:1.75cqw}
    .scene[data-led] .legend{color:#8cffb5}
    .track[data-led] .legend{color:#ffa59a}
    .knob .legend{text-transform:none;font-size:1.08cqw}
    .track .cap::after{content:attr(data-index);font:700 .95cqw Arial;text-shadow:0 0 3px #fff8;color:#292728}
    .track .cap{display:grid;place-content:center}
    @container(max-width:739px){
      .caption{font-size:min(1.95cqw,14px)}
      .caption.letter{font-size:min(4cqw,22px)}
      .knob .legend{font-size:min(1.9cqw,13px)}
      .track .cap::after{font-size:min(2.2cqw,14px)}
    }`;
  root.append(css);
  tracks.forEach((b, i) => (b.querySelector(".cap").dataset.index = i + 1));
  css.textContent +=
    ".key:after{content:'';position:absolute;bottom:2%;left:10%;width:80%;height:4px;background:var(--side);border-radius:8px}.key.demo{box-shadow:inset 0 0 0 4px #21caac}.pad.demo{outline:2px solid white}";
  const piano = [...root.querySelectorAll(".key")];
  const engine = NightSet(await createNightSet());
  const persist = await openNightCard(engine, (v) => text($("#cardStatus"), v));
  $("#mount").append(device);
  $("#loading").hidden = true;
  $("main").hidden = false;
  $("#sound").disabled = false;
  const order = [6, 8, 3, 4, 7],
    pageNotes = [38, 24, 35, 36, 39];
  const tabs = [...document.querySelectorAll("[data-go]")];
  const clock = Array.from({ length: 16 }, () => $("#clock").appendChild(document.createElement("i")));
  const ctx = $("#oled").getContext("2d"),
    image = ctx.createImageData(128, 64);
  const ledCache = new Uint8Array(384);
  let pageKey,
    oledKey,
    folderKey,
    s = engine.read(),
    commits = s.commits;
  let audio,
    gain,
    sound = false,
    audioTime = 0,
    wall = performance.now(),
    meter = 0;
  let timers = [],
    demo = false;
  // Print the original Pocket pad labels straight from the initial C++ frame.
  const legend = ["#abe1ff", "#ffc3d5", "#a9f3b4", "#ffeb98", "#ffd1a0", "#c6c1fc", "#92e9dd", "#f3bbef"];
  const chooser = { 35: "Patterns", 36: "Mixer", 38: "Drums", 39: "Files", 24: "Voice" };
  const letters = [..."ABCDE123FGHIJ456KLMNO789PQRST", "ESC", "0", "DEL", ..."UVWXYZ", "Space", "OK"];
  function square(id, label, color) {
    const tile = $("#" + id + "-grid").appendChild(document.createElement("span"));
    tile.textContent = label;
    if (color) tile.style.backgroundColor = color;
  }
  for (let i = 0; i < 40; i++) {
    const n = 32 - 8 * Math.floor(i / 8) + (i % 8);
    if (i < 16) square("map", chooser[n] ? chooser[n] + " " + n : "–", chooser[n] ? "#c3eee0" : "");
    square(
      "hits",
      engine.label(n).replace("\n", " "),
      i < 8 ? null : legend[Math.floor((i - 8) / 16) * 4 + Math.floor((i % 8) / 2)]
    );
    square(
      "keys",
      letters[i],
      letters[i] === "OK"
        ? legend[2]
        : letters[i] === "ESC"
          ? legend[1]
          : Number.isInteger(+letters[i])
            ? legend[0]
            : ""
    );
  }
  const details = $("details");
  let restoreClosed = false;
  window.addEventListener("beforeprint", () => {
    restoreClosed = !details.open;
    details.open = true;
  });
  window.addEventListener("afterprint", () => {
    if (restoreClosed) details.open = false;
  });
  $("#print").onclick = () => window.print();
  const tip = [
    [
      "Play Pocket",
      "Tap a colored block from lower left to lower right, then upper left to upper right. Hear 32, 64, 96 and 127. The top row changes tuning.",
      "Hear all 32",
    ],
    [
      "Split the keys",
      "Blue plays the lower voice and gold the upper. Tap the first row to change voices or Ember. Pick a numbered pad for the first upper key. Hold Sustain and switch pages.",
      "Hear both sides",
    ],
    [
      "Launch a break",
      "Press Play. Tap Break on the bottom row to drop Halo on the next bar. Halo brings it back. White means queued. The top row sets when recording begins.",
      "Cue break",
    ],
    [
      "Mix a pass",
      "Rows set lower keys, upper keys, drums, band and Main. Tap a value, then play. K8 changes Main everywhere. Try a lower level before saving.",
      "Set Main to 75%",
    ],
    [
      "Name this set",
      "Stop. Choose Save as and type on the pads, or use the shortcut for JAZZ 90. OK previews. To recall, select a set and press Load.",
      "Type JAZZ 90",
    ],
  ];
  function help(i) {
    if (s.choosing)
      return [
        "Choose a page",
        "Blue switches, green stays. Hold a pad to preview it on the OLED. Release to switch. Repeat Shift + Select to cancel.",
        "Cancel",
      ];
    if (i !== 4) return tip[i];
    if (s.loading)
      return [
        "Load this folder?",
        (s.dirty ? "This discards unsaved edits. " : "") +
          "Check the name above. Release keys and sustain. Tap Track 4 to load stopped or ESC to cancel.",
        "Track 4 · Load",
      ];
    if (s.mode === 2)
      return [
        "Name on the pads",
        "A–Z, digits and spaces. K1 moves the cursor. DEL erases. Press OK to review or ESC to cancel.",
        "OK · Review",
      ];
    if (s.mode === 3)
      return [
        "Confirm the name",
        "Tap Track 1 below the pads to save a new folder. ESC returns to the draft.",
        "Track 1 · Save",
      ];
    if (s.mode === 4)
      return [
        "Name already used",
        "Track 2 replaces this folder with the current settings and take. ESC returns to the draft.",
        "Track 2 · Replace",
      ];
    if (s.mode === 5)
      return [
        "Use at boot?",
        "Track 3 selects this saved folder for the next start. It leaves the open set unchanged.",
        "Track 3 · Confirm",
      ];
    if (s.playing || s.paused || s.armed)
      return [
        "Stop to save",
        "Stop closes any active take. The settings and take stay in RAM until you save.",
        "Stop",
      ];
    return tip[i];
  }
  function display() {
    const key = s.lines.join(" · ") + ":" + s.mode;
    if (key === oledKey && s.mode !== 2) return;
    oledKey = key;
    $("#oled").setAttribute("aria-label", s.lines.join(" · "));
    for (let i = 0; i < 8192; ++i) {
      let on = s.pixels[(i >> 10) * 128 + (i % 128)] & (1 << ((i >> 7) & 7));
      image.data.set(on ? [153, 255, 218, 255] : [0, 0, 0, 0], 4 * i);
    }
    ctx.putImageData(image, 0, 0);
  }
  function readPanel() {
    s = engine.read();
    if (s.commits !== commits) {
      commits = s.commits;
      persist();
    }
    meter = Math.max(meter * 0.91, s.meter / 32768);
    $("#mix i").style.width = Math.min(100, meter * 150) + "%";
    const step = Math.floor(s.position / 5760);
    text($("#beat"), 1 + (Math.floor(step / 16) % 8) + "." + (1 + (Math.floor(step / 4) % 4)));
    clock.forEach((v, j) => v.classList.toggle("current", s.playing && j === step % 16));
    text($("#play"), s.playing ? "Ⅱ Pause" : s.paused ? "▶ Continue" : "▶ Play");
    text($("#rec"), s.recording ? "● End T4" : s.armed ? "● Armed" : "● Record");
    text($("#panic"), s.panic ? "Resume" : "Panic");
    text($("#pedal"), s.pedal ? "Lift Sustain" : "Hold Sustain");
    pressed($("#rec"), s.recording || s.armed);
    pressed($("#panic"), s.panic);
    pressed($("#pedal"), s.pedal);
    const i = order.indexOf(s.page),
      files = i === 4 && !s.choosing;
    const hint = help(i);
    $("#try").disabled =
      !demo && !s.choosing && ((i === 1 && !!(s.held || s.pedal)) || (i < 3 && !!s.panic));
    text($("#step"), s.choosing ? "R68 chooser" : "Step " + (i + 1) + " of 5");
    text($("#heading"), hint[0]);
    text($("#how"), hint[1]);
    text($("#try"), demo ? "End demo" : hint[2]);
    text(
      $("#bank"),
      s.choosing
        ? "5 pages"
        : [s.kitName, "Split " + s.split, s.rows + " / 56 events", "K8 · Main", "Virtual card"][i]
    );
    text($("#next"), files && (s.loading || s.mode > 1) ? "ESC" : i === 4 ? "Drums ↗" : "Next →");
    $("#next").hidden = !!s.choosing;
    text($("#message"), s.queued >= 0 ? (s.queued ? "Break" : "Halo") + " on next bar" : s.message);
    text($("#choose"), s.choosing ? "Cancel chooser" : "Shift + Select");
    pressed($("#choose"), s.choosing);
    tabs.forEach((button, j) => pressed(button, j === i && !s.choosing));
    $("main").dataset.page = String(s.page);
    $("#files").hidden = !files;
    const browsing = s.mode === 1 && !s.loading;
    for (const id of ["save", "load", "mark", "sampleName", "directory"])
      $("#" + id).disabled = !browsing || !!(s.playing || s.paused || s.armed);
    $("#restart").disabled = !!(s.playing || s.paused || s.armed || s.pedal || s.held || !browsing);
    if (folderKey !== s.directory.join("/")) {
      folderKey = s.directory.join("/");
      $("#directory").replaceChildren(
        ...s.directory.map((name, j) => new Option(j + 1 + " · " + name, j))
      );
    }
    $("#directory").selectedIndex = s.selected;
    text($("#current"), s.name + (s.dirty ? " *" : ""));
    text($("#revision"), "v" + s.revision + (s.dirty ? " · Edited" : " · Saved"));
    text($("#boot"), "At boot · " + (s.boot || "NIGHT 8") + " · " + s.count + " of 12 folders");
    text($("#left"), s.left + " · " + s.lower + "%");
    text($("#right"), s.right + " · " + s.upper + "%");
    $("#zones i").style.width = Math.max(0, Math.min(100, (s.split - 48 - device.octave * 12) * 4)) + "%";
    text(
      $("#zoneNote"),
      "Split " + s.split + " · " + (s.pedal ? "Sustaining" : "Pedal up") + " · " + s.held + " held"
    );
    text($("#kit"), s.kitName + " · " + s.drums + "%");
    text($("#fx"), (s.ember ? "Ember" : "Dry") + " · Main " + s.main + "%");
    text(
      $("#level"),
      "Band " +
        s.band +
        "% · " +
        (s.reed + s.bells + s.pocket + s.soft) +
        " voices · " +
        (s.first ? "First note" : "On Play")
    );
    text(
      $("#stats"),
      "Loaded " +
        s.verified +
        " source bytes · " +
        s.events +
        " band events · " +
        s.rows +
        " T4 events · " +
        s.steals +
        " sample steals · " +
        s.starved +
        " starved blocks · " +
        s.clips +
        " clips"
    );
    display();
    for (let n = 0; n < 128; n++) {
      const at = n * 3;
      if (s.leds[at] && (s.leds[at] !== ledCache[at] || s.leds[at + 2] !== ledCache[at + 2])) {
        if (!device.receive(device.ports.feedback, s.leds.subarray(at, at + 3)))
          throw Error("LED rejected " + n);
      }
    }
    ledCache.set(s.leds);
    const showing = $("#labels").checked;
    const key = [
      s.page,
      s.choosing,
      s.mode,
      s.loading,
      s.split,
      s.count,
      s.selected,
      device.octave,
      showing,
    ].join();
    if (key !== pageKey) {
      pageKey = key;
      pads.forEach(({ b, cap, original }) => {
        const n = Number(b.dataset.note),
          label = engine.label(n);
        text(cap, showing ? label : "");
        cap.classList.toggle("letter", label.length === 1);
        b.title = label.replace("\n", " ");
        b.setAttribute("aria-label", original + (label ? " · " + b.title : ""));
      });
      const names = [
        files ? (s.mode === 2 ? "Cursor" : "Browse") : "Split",
        "Lower",
        "Upper",
        "Pads",
        "Band",
        "Kit",
        "Ember",
        "Main",
      ];
      knobs.forEach((el, j) => text(el, showing ? names[j] : "K" + (j + 1)));
      piano.forEach((btn) =>
        btn.style.setProperty(
          "--side",
          !showing
            ? "transparent"
            : 48 + device.octave * 12 + Number(btn.dataset.index) < s.split
              ? "#2b83ef"
              : "#ffbd23"
        )
      );
    }
    pads.forEach(({ b, cap }) =>
      cap.classList.toggle("inverse", s.leds[Number(b.dataset.note) * 3] < 149)
    );
  }

  function pump() {
    const now = performance.now();
    if (document.hidden) {
      wall = now;
      return;
    }
    if (sound && audio?.state === "running") {
      audioTime = Math.max(audioTime, audio.currentTime + 0.006);
      while (audioTime < audio.currentTime + 0.042) {
        const pcm = engine.render(12);
        const block = audio.createBuffer(2, 768, 48000);
        for (let c = 0; c < 2; ++c) {
          const lane = block.getChannelData(c);
          for (let j = 0; j < 768; ++j) lane[j] = pcm[2 * j + c] / 32768;
        }
        const src = audio.createBufferSource();
        src.buffer = block;
        src.connect(gain);
        src.start(audioTime);
        audioTime += 0.016;
      }
      wall = now;
    } else {
      wall = Math.max(wall, now - 100);
      let count = Math.floor((now - wall) * 0.75);
      while (count > 0) {
        const n = Math.min(count, 32);
        engine.render(n);
        count -= n;
        wall += n / 0.75;
      }
    }
  }
  async function enable(on) {
    try {
      if (on && !audio) {
        audio = new AudioContext({ latencyHint: "interactive" });
        gain = audio.createGain();
        gain.connect(audio.destination);
      }
      if (on) await audio.resume();
      sound = on;
      gain.gain.value = on ? 0.65 : 0;
      audioTime = 0;
      text($("#sound"), on ? "Sound on" : "Enable sound");
      pressed($("#sound"), on);
      return true;
    } catch {
      sound = false;
      text($("#sound"), "Audio unavailable");
      return false;
    }
  }

  const send = (port, bytes) => engine.input(port, bytes, performance.now());
  const edge = (n, on) => send(1, [on ? 144 : 128, n, on ? 127 : 0]);
  const pedal = (on) => send(0, [176, 64, on ? 127 : 0]);
  const tap = (n) => {
    edge(n, true);
    edge(n, false);
  };
  function chord(n) {
    const shiftHeld = engine.read().shift;
    if (!shiftHeld) edge(98, true);
    tap(n);
    if (!shiftHeld) edge(98, false);
  }
  function go(note) {
    if (!engine.read().choosing) chord(86);
    tap(note);
  }
  function type() {
    [32, 28, 32, 5, 5, 6, 23, 14, 7].forEach(tap);
  }
  function endDemo() {
    for (const timer of timers) clearTimeout(timer);
    timers = [];
    if (demo === "split") {
      for (const n of [s.split - 1, s.split]) send(0, [128, n, 0]);
      pedal(false);
    }
    demo = false;
    root.querySelectorAll(".demo").forEach((el) => el.classList.remove("demo"));
  }
  function later(ms, fn) {
    timers.push(
      setTimeout(() => {
        fn();
        readPanel();
      }, ms)
    );
  }
  function highlight(selector) {
    root.querySelectorAll(".demo").forEach((el) => el.classList.remove("demo"));
    root.querySelector(selector)?.classList.add("demo");
  }
  async function example() {
    if (demo) {
      endDemo();
      return;
    }
    if (s.choosing) {
      chord(86);
      return;
    }
    if (s.page === 7) {
      if (s.playing || s.paused || s.armed) tap(81);
      else if (s.loading) tap(67);
      else if (s.mode === 1) type();
      else tap([0, 0, 7, 64, 65, 66][s.mode]);
      return;
    }
    if (s.page === 4) {
      tap(5);
      return;
    }
    if (!sound && !(await enable(true))) return;
    if (s.page === 6) {
      demo = "drums";
      for (let j = 0; j < 32; ++j) {
        const n = (j < 16 ? 16 : 0) + 2 * (Math.floor(j / 4) % 4) + [0, 1, 8, 9][j % 4];
        later(j * 210, () => {
          highlight('.pad[data-note="' + n + '"]');
          tap(n);
        });
      }
      later(32 * 210, endDemo);
    } else if (s.page === 8) {
      if (s.held || s.pedal) return;
      demo = "split";
      pedal(true);
      [s.split - 1, s.split].forEach((n, j) => {
        later(j * 370, () => {
          highlight('.key[data-index="' + (n - 48 - device.octave * 12) + '"]');
          send(0, [144, n, 96]);
        });
        later(j * 370 + 220, () => send(0, [128, n, 0]));
      });
      later(1150, endDemo);
    } else if (s.page === 3) {
      if (!s.playing) tap(91);
      tap(1);
    }
  }
  const focus = () => device.focus({ preventScroll: true });
  const bind = (selector, fn) => {
    const button = $(selector);
    button.addEventListener("mousedown", (e) => e.preventDefault());
    button.onclick = async () => {
      if (selector !== "#try") endDemo();
      await fn();
      if (selector !== "#restart") focus();
      readPanel();
    };
  };
  bind("#sound", () => enable(!sound));
  bind("#play", () => tap(91));
  bind("#stop", () => tap(81));
  bind("#rec", () => tap(93));
  bind("#panic", () => chord(s.panic ? 91 : 81));
  bind("#pedal", () => pedal(!s.pedal));
  bind("#focus", focus);
  bind("#choose", () => chord(86));
  bind("#back", () => chord(66));
  tabs.forEach((b) => bind('[data-go="' + b.dataset.go + '"]', () => go(+b.dataset.go)));
  bind("#try", example);
  bind("#next", () => {
    if (s.page === 7 && (s.loading || s.mode > 1)) tap(13);
    else go(pageNotes[(order.indexOf(s.page) + 1) % 5]);
  });
  bind("#save", () => tap(32));
  bind("#load", () => tap(33));
  bind("#mark", () => tap(39));
  bind("#sampleName", type);
  bind("#restart", () => $("#resetDialog").showModal());
  $("#resetDialog").onclose = () => {
    if ($("#resetDialog").returnValue === "restart") {
      engine.boot(false);
      readPanel();
    }
    $("#resetDialog").returnValue = "";
    focus();
  };
  $("#directory").onchange = (e) => {
    const j = e.target.selectedIndex;
    tap(j < 8 ? 24 + j : 8 + j);
    readPanel();
  };
  $("#labels").onchange = readPanel;
  device.addEventListener("focusin", () => {
    pressed($("#focus"), true);
    text($("#focus"), "Keyboard active");
  });
  device.addEventListener("focusout", () => {
    pressed($("#focus"), false);
    text($("#focus"), "Enable keyboard");
  });
  device.addEventListener("midioutput", ({ detail }) => {
    endDemo();
    send(detail.portId, detail.bytes);
    readPanel();
  });
  for (const type of ["pointercancel", "lostpointercapture", "focusout"]) {
    root.addEventListener(
      type,
      (e) => {
        const b = e.target.closest(".pad,.track");
        if (b) engine.cancel(+b.dataset.note);
      },
      true
    );
  }
  function blur() {
    endDemo();
    engine.cancel();
    device.releaseAll();
    readPanel();
  }
  window.addEventListener(
    "blur",
    (e) => {
      if (e.target === window) blur();
    },
    true
  );
  window.addEventListener("pagehide", blur, true);
  document.addEventListener(
    "visibilitychange",
    () => {
      if (document.hidden) blur();
    },
    true
  );
  device.addEventListener(
    "keydown",
    (ev) => {
      if (ev.code === "Escape") blur();
    },
    true
  );
  readPanel();
  setInterval(pump, 8);
  setInterval(() => {
    if (!document.hidden) readPanel();
  }, 50);
})().catch((err) => {
  document.querySelector("main").hidden = true;
  const banner = document.getElementById("loading");
  banner.hidden = false;
  banner.textContent = "Night 8 could not start. " + err.message;
  console.error(err);
});
