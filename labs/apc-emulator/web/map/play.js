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
  if (location.protocol !== "file:") $(".brand").hidden = $("#original").hidden = false;
  const { title, two, modes, kits, banks, list } = MapViews;
  $("#print").onclick = () => window.print();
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
  const m = await createSurfaceEngine();
  function cell(parent, value, color) {
    const tile = $(parent).appendChild(document.createElement("span"));
    tile.textContent = value;
    tile.style.backgroundColor = color;
  }
  for (let i = 0; i < 16; i++)
    cell("#destinations", MapViews.names[i] || "", i === 6 ? "#97f1c3" : i < 10 ? "#a8defa" : "#ecedef");
  const tint = ["#a8defa", "#ffc0cb", "#a6ebad", "#ffeb98", "#ffd1a0", "#c6c1fc", "#92e9dd", "#f3bbef"];
  for (let i = 0; i < 40; i++) {
    const hit = m._mapHit(i),
      voice = hit >> 7;
    cell(
      "#drum-map",
      i < 8 ? kits[i] : MapViews.drums[voice] + " " + (hit % 128),
      i < 8 ? "#daece7" : tint[voice]
    );
  }
  const clock = list(16, () => $("#clock").appendChild(document.createElement("i")));
  const ctx = $("#oled").getContext("2d"),
    image = ctx.createImageData(128, 64);
  let oledKey;
  function screen(lines, raw) {
    const key = lines.join(" · ");
    if (key === oledKey && !raw) return;
    oledKey = key;
    text($("#oled-text"), key);
    const pixels = raw || new Uint8Array(1024);
    if (!raw)
      lines.forEach((line, i) => {
        const scale = i === 1 && line.length <= 10 ? 2 : 1;
        const top = [1, 16, 39, 54][i];
        [...line.slice(0, 20).toUpperCase()].forEach((ch, j) => {
          for (let x = 0; x < 5; x++) {
            const bits = m._mapGlyph(ch.charCodeAt(0), x);
            for (let y = 0; y < 7; y++)
              if (bits & (1 << y))
                for (let u = 0; u < scale; u++)
                  for (let v = 0; v < scale; v++) {
                    const xx = 4 + (j * 6 + x) * scale + u,
                      yy = top + y * scale + v;
                    pixels[(yy >> 3) * 128 + xx] |= 1 << (yy & 7);
                  }
          }
        });
      });
    for (let i = 0; i < 8192; i++) {
      const n = i * 4;
      image.data[n] = 148;
      image.data[n + 1] = 255;
      image.data[n + 2] = 218;
      image.data[n + 3] = pixels[(i >> 10) * 128 + (i % 128)] & (1 << ((i >> 7) & 7)) ? 255 : 0;
    }
    ctx.putImageData(image, 0, 0);
  }
  const fileHelp = {
    browse: "Browse with K1. Choose Save As at the top left. ESC returns to the previous page.",
    edit: "Enter JAZZ 90. Turn K1 to move the cursor. OK previews. ESC discards this name.",
    save: "Release OK and tap Track 1 to save in memory. ESC returns to the draft.",
    replace: "Name in use. Tap Track 2 to replace, or ESC to keep editing.",
    boot: "Tap Track 3 to mark this set for boot, or ESC to cancel.",
  };
  let audio,
    gain,
    sound = false;
  let previousFile;
  function paint(view) {
    const { ui: u, state: s, files: f, name } = view;
    const choosing = !!u.selecting,
      online = u.panel && u.keybed;
    const target = u.candidate < 0 ? u.page : u.candidate;
    const track = "T" + (u.track + 1) + " " + s.tracks[u.track].name;
    const bank = banks[u.bank];
    const main = s.strips[7].level;
    pressed($("#cross"), u.cross);
    pressed($("#panel"), !u.cross);
    text(
      $("#method"),
      u.cross
        ? "Hold Shift and tap Sustain. If Sustain arrives first, Shift has 40 ms to join it."
        : "Hold Shift and tap Select, just above Stop. Sustain stays musical."
    );
    text($("#open span"), choosing ? "Cancel chooser" : "Open chooser");
    text($("#back"), "← " + title(u.previous));
    $("#back").disabled = choosing || !online;
    for (const id of ["open", "sustain", "play", "stop", "rec", "panic", "reverse"])
      $("#" + id).disabled = !online;
    $("#reverse").disabled = !online || !!u.shiftDown || !!u.pedalState;
    $("#page").dataset.index = u.page;
    $("#page").dataset.choosing = +choosing;
    text(
      $("#page"),
      choosing
        ? u.candidate < 0
          ? "Choose a page"
          : target >= u.count
            ? "Empty pad"
            : title(target)
        : f
          ? "Files · " + (f.mode === "edit" ? "Save As" : f.mode === "browse" ? "Directory" : "Confirm")
          : name
    );
    text($("#location"), choosing ? "From " + name : "Page " + two(u.page));
    text(
      $("#bank"),
      choosing ? u.count + " slots" : u.page === 6 ? kits[u.kit] : f ? f.writes + " saved" : bank
    );
    text(
      $("#help"),
      choosing
        ? "Tap blue to switch. Hold a pad to preview it in white. Tap green or repeat the chord to cancel."
        : f
          ? fileHelp[f.mode]
          : view.help
    );
    $("#velocities").hidden = choosing || u.page !== 6;
    $("#colors").hidden = !choosing;
    text(
      $("#track"),
      (f ? "K1 · " + (f.mode === "edit" ? "Cursor" : "Directory") : modes[u.mode] + " · " + track) +
        "\nKnobs · " +
        bank +
        " · K8 Main · " +
        main +
        "\nRecord starts · " +
        (u.first ? "First note" : "Play")
    );
    text($("#status"), u.message);
    text($("#play"), s.playing ? "Ⅱ Pause" : s.paused ? "▶ Continue" : "▶ Play");
    text(
      $("#rec"),
      s.recorder >= 0 ? "■ End take" : u.armed >= 0 ? "● Armed T" + (u.armed + 1) : "● Record"
    );
    text($("#panic"), s.panic ? "Resume" : "Panic");
    pressed($("#rec"), s.recorder >= 0 || u.armed >= 0);
    pressed($("#panic"), s.panic);
    text($("#beat"), two(s.bar) + "." + two(s.step));
    text($("#tempo"), s.bpm + " BPM");
    clock.forEach((b, i) => b.classList.toggle("current", s.playing && s.step === i));
    text(
      $("#key-state"),
      !u.keybed
        ? "Off"
        : ["Pedal up", "Waiting", "Sustaining", "Page chord"][u.pedalState] + " · " + s.held[0] + " held"
    );
    text(
      $("#panel-state"),
      !u.panel ? "Off" : u.shiftDown ? "Shift down" : choosing ? "Choosing" : "Ready"
    );
    text(
      $("#guest-state"),
      !u.guest ? "Off" : (u.guestPedal ? "Sustaining" : "Pedal up") + " · " + s.held[1] + " held"
    );
    pressed($("#sustain"), u.pedalState);
    $("#other").checked = u.guestPedal;
    text($("#sustain"), u.pedalState ? "Lift Sustain" : "Hold Sustain");
    if (gain) gain.gain.value = sound && !s.panic ? 0.65 : 0;
    const lines = choosing
      ? [
          "PAGES / " + two(u.page) + " " + name,
          target >= u.count ? "EMPTY" : title(target),
          u.candidate < 0 ? "GREEN STAYS" : "RELEASE TO CHOOSE",
          "REPEAT TO CANCEL",
        ]
      : [
          two(u.page) + " " + name + " / " + bank,
          u.page === 6 ? kits[u.kit] : track,
          modes[u.mode] + " / MAIN " + main,
          s.panic
            ? "PANIC - SHIFT PLAY"
            : s.recorder >= 0
              ? "RECORD T" + (s.recorder + 1)
              : u.armed >= 0
                ? "ARM T" + (u.armed + 1) + " / " + (u.first ? "NOTE" : "PLAY")
                : s.playing
                  ? "PLAY " + s.bpm + " BPM"
                  : s.paused
                    ? "PAUSED"
                    : u.pedal
                      ? "SUSTAIN"
                      : "STOPPED",
        ];
    if (!f || f !== previousFile) screen(f ? f.lines : lines, f?.pixels);
    previousFile = f;
    const labels = $("#labels").checked;
    pads.forEach(({ b, cap, original }, i) => {
      const p = view.pads[i];
      text(cap, labels ? p.label : "");
      cap.classList.toggle("inverse", p.mode < 148);
      cap.classList.toggle("letter", p.label.length === 1);
      const label = original + (p.tip ? " · " + p.tip : "");
      if (b.title !== (p.tip || "")) {
        b.title = p.tip || "";
        b.setAttribute("aria-label", label);
      }
    });
    knobs.forEach((node, i) => {
      const k = view.knobs[i];
      text(
        node,
        !labels || !k
          ? "K" + (i + 1)
          : k.label.split(" ")[0] + (device.clientWidth >= 740 ? " · " + k.value : "")
      );
    });
  }

  const ports = { ...device.ports, guest: "other" };
  const edges = $("#edges");
  function log(id, bytes, music = false) {
    const [status, n, value] = bytes;
    const panel = id === ports.panel;
    const source = panel ? "1 Panel" : id === ports.keybed ? "0 Keys" : "Guest";
    const name =
      status === 176
        ? n === 64
          ? "Sustain"
          : "K" + (n - 47)
        : panel
          ? { 98: "Shift", 86: "Select", 81: "Stop", 91: "Play", 93: "Record" }[n] || "Note " + n
          : "Key " + n;
    const row = document.createElement("li");
    const hex = [...bytes]
      .map((b) => b.toString(16).padStart(2, "0"))
      .join(" ")
      .toUpperCase();
    const edge = status === 176 && n !== 64 ? "" : status === 128 || !value ? " ↑" : " ↓";
    for (const word of [
      Math.floor(performance.now()),
      music ? "Music" : "Input",
      source,
      name + edge,
      hex,
    ])
      row.appendChild(document.createElement("span")).textContent = word;
    if (music) row.className = "music";
    edges.prepend(row);
    if (edges.children.length > 12) edges.lastChild.remove();
  }
  const desk = await createMapDesk({
    factory: async () => m,
    ports,
    change: paint,
    feedback: (id, bytes) => device.receive(id, bytes),
    action: (a) => {
      if (a.type === "midi" && a.ok) log(a.portId, a.bytes, true);
    },
  });
  const send = (id, bytes) => {
    log(id, bytes);
    return desk.input(id, bytes);
  };
  const edge = (n, on) => send(ports.panel, [on ? 144 : 128, n, on ? 127 : 0]);
  const sustain = (on) => send(ports.keybed, [176, 64, on ? 127 : 0]);
  const trigger = (cross, on) => (cross ? sustain(on) : edge(86, on));
  const tap = (n) => {
    edge(n, true);
    edge(n, false);
  };
  function withShift(fn) {
    const held = desk.view().ui.shiftDown;
    if (!held) edge(98, true);
    fn();
    if (!held) edge(98, false);
  }
  let reverseTimer, reverseMode;
  function stopReverse() {
    if (!reverseTimer) return;
    clearTimeout(reverseTimer);
    reverseTimer = null;
    trigger(reverseMode, false);
  }
  function focus() {
    device.focus({ preventScroll: true });
  }
  const focusState = (on) => {
    text($("#focus"), on ? "Keyboard active" : "Enable keyboard");
    pressed($("#focus"), on);
  };
  device.addEventListener("focusin", () => focusState(true));
  device.addEventListener("focusout", () => focusState(false));
  device.addEventListener("midioutput", ({ detail: d }) => {
    send(d.portId, d.bytes);
  });
  for (const type of ["pointercancel", "lostpointercapture", "focusout"]) {
    root.addEventListener(
      type,
      (e) => {
        const button = e.target.closest(".pad,.track");
        if (button) desk.cancel(Number(button.dataset.note));
      },
      true
    );
  }
  function blur() {
    stopReverse();
    desk.releaseAll();
    $("#other").checked = false;
  }
  window.addEventListener("blur", blur);
  window.addEventListener("pagehide", blur, true);
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) blur();
  });
  device.addEventListener(
    "keydown",
    (e) => {
      if (e.code === "Escape") blur();
    },
    true
  );
  for (const node of document.querySelectorAll("main button,header button"))
    node.addEventListener("mousedown", (e) => e.preventDefault());
  $("#cross").onclick = () => {
    stopReverse();
    desk.option("strategy", 1);
    focus();
  };
  $("#panel").onclick = () => {
    stopReverse();
    desk.option("strategy", 0);
    focus();
  };
  $("#open").onclick = () => {
    stopReverse();
    const u = desk.view().ui;
    if (u.cross && u.pedalState) {
      withShift(() => {});
      return;
    }
    withShift(() => {
      trigger(u.cross, true);
      trigger(u.cross, false);
    });
    focus();
  };
  $("#reverse").onclick = () => {
    stopReverse();
    reverseMode = desk.view().ui.cross;
    trigger(reverseMode, true);
    reverseTimer = setTimeout(() => {
      reverseTimer = null;
      withShift(() => trigger(reverseMode, false));
    }, 20);
    focus();
  };
  $("#sustain").onclick = () => {
    stopReverse();
    sustain(!desk.view().ui.pedalState);
    focus();
  };
  $("#back").onclick = () => {
    withShift(() => tap(66));
    focus();
  };
  $("#play").onclick = () => {
    tap(91);
    focus();
  };
  $("#rec").onclick = () => {
    tap(93);
    focus();
  };
  $("#stop").onclick = () => {
    tap(81);
    focus();
  };
  $("#panic").onclick = () => {
    withShift(() => tap(desk.view().state.panic ? 91 : 81));
    $("#other").checked = false;
    focus();
  };
  $("#focus").onclick = focus;
  $("#guide").onclick = () => $("#card").showModal();
  $("#card").onclose = focus;
  $("#labels").onchange = () => {
    desk.refresh();
    focus();
  };
  $("#display").onchange = (e) => {
    $("#monitor").hidden = !e.target.checked;
    focus();
  };
  $("#probes").onchange = (e) => {
    desk.option("probes", e.target.checked);
    focus();
  };
  $("#other").onchange = (e) => {
    const on = e.target.checked;
    send(ports.guest, [on ? 144 : 128, 71, on ? 90 : 0]);
    send(ports.guest, [176, 64, on ? 127 : 0]);
    focus();
  };
  for (const [id, which] of [
    ["cable0", "keybed"],
    ["cable1", "panel"],
  ])
    $("#" + id).onchange = (e) => {
      stopReverse();
      desk.connect(which, e.target.checked);
      device.releaseAll();
      focus();
    };

  let last = performance.now(),
    next = 0;
  $("#sound").onclick = async () => {
    try {
      if (!audio) {
        audio = new AudioContext({ sampleRate: 48000 });
        gain = audio.createGain();
        gain.gain.value = 0;
        gain.connect(audio.destination);
      }
      if (!sound) await audio.resume();
      sound = !sound;
      next = audio.currentTime;
      pressed($("#sound"), sound);
      text($("#sound"), sound ? "Sound on" : "Sound off");
      desk.refresh();
      focus();
    } catch (error) {
      text($("#status"), error.message);
    }
  };
  function pump() {
    const t = performance.now();
    desk.tick();
    if (sound && audio.state === "running") {
      next = Math.max(next, audio.currentTime + 0.004);
      while (next < audio.currentTime + 0.032) {
        const buffer = audio.createBuffer(2, 512, 48000);
        desk.session.render(8).forEach((channel, i) => buffer.copyToChannel(channel, i));
        const source = audio.createBufferSource();
        source.buffer = buffer;
        source.connect(gain);
        source.start(next);
        next += 512 / 48000;
      }
      last = t;
    } else {
      const n = Math.floor((Math.min(t - last, 100) * 48) / 64);
      for (let b = n; b > 0; b -= 32) desk.session.render(Math.min(b, 32));
      last = t - (((t - last) * 48) % 64) / 48;
    }
  }
  $("#mount").replaceWith(device);
  setInterval(pump, 8);
  setInterval(() => desk.refresh(), 1000 / 25);
  device.classList.add("initial");
  focus();
  device.addEventListener("focusout", () => device.classList.remove("initial"), { once: true });
})().catch((err) => {
  const mount = document.querySelector("#mount");
  if (mount) mount.textContent = "The music engine could not start. Reload the chooser to try again.";
  document.querySelector("#status").textContent = err.message;
  console.error(err);
});
