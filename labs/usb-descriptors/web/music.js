// Inputs are the same state and event indices used by the visible workbench.
const music = (() => {
  const keys = [48, 55, 59, 64, 69, 74]; // host/studio.py six-voice test
  const run = (pitches, gap = 0.15) => pitches.map((key, i) => [key, i * gap, 0.46, 0.085, "triangle"]);
  let streams = [],
    gear = [],
    cover = 5,
    previous;
  const cue = document.createElement("span");
  cue.className = "mm-cue";
  document.querySelector(".mast").append(cue);

  function desk() {
    // One pluck per MIDI cable. Alternate left/right for each audio pair.
    const notes = [];
    for (let pair = 0; pair < channels / 2; pair++)
      for (let i = 0; i < ports; i++)
        notes.push([
          keys[i] + pair * 2,
          (pair * (ports + 1) + i) * 0.16,
          0.43,
          0.092,
          pair === 1 ? "sine" : "triangle",
          i % 2 ? 0.55 : -0.55,
        ]);
    mmSound.score(notes);
  }
  function roles() {
    const mode = Number($("r50-map").dataset.mode);
    // Opposite directions for device and host. A two-note cadence for ROM.
    mmSound.score(
      run(
        [
          [62, 50],
          [50, 57, 62, 65],
          [65, 62, 57, 50],
        ][mode],
      ),
    );
  }
  function hubClock(count = 6, tick = false) {
    // R79 traffic.hpp sends alternating note-on/off packets every 10 ms.
    // Slow the packet pattern for audition. A port without MIDI is a lower pluck.
    const notes = [];
    for (const [i, s] of streams.entries()) {
      if (s.kind.startsWith("MIDI")) {
        const first = Math.max(0, Math.floor(s.units / 2) - count);
        for (let j = 0; j < count; j++)
          notes.push([
            36 + ((first + j) % 48),
            j * (tick ? 0.11 : 0.14),
            0.21,
            0.075,
            "triangle",
            i % 2 ? 0.4 : -0.4,
          ]);
      } else {
        notes.push([keys[(s.path + i) % 6], (i % 4) * 0.045, 0.28, 0.06, "sine"]);
      }
    }
    if (!streams.length && !tick) {
      gear.forEach((slot, i) => {
        if (slot.options?.length) notes.push([keys[i % 6], i * 0.14, 0.44, 0.092, "triangle"]);
      });
    }
    mmSound.score(notes, !tick);
  }
  function timing(index) {
    const info = JSON.parse($("r45-data").textContent);
    const live = $("r45-live").getAttribute("aria-pressed") === "true";
    const rows = live ? info.live : info.replay;
    const notes = [];
    rows.forEach((r, side) =>
      r.latency_us.forEach((delay, i) => {
        if (index !== undefined && i !== index) return;
        const t = (index === undefined ? i * 0.245 : 0) + delay / 1e6;
        notes.push([[62, 69, 72, 74][i % 4], t, 0.12, 0.105, "triangle", side ? 1 : -1]);
      }),
    );
    mmSound.score(notes);
  }
  function reconnect(i) {
    const w = JSON.parse($("s84-data").textContent).windows[i];
    const start = w ? Math.max(0, w.begin / 48000 - 0.2) : 0;
    mmSound.clip("audio/glass.wav", {
      offset: start,
      duration: w ? w.frames / 48000 + 0.42 : Infinity,
    });
  }
  function set(i) {
    return mmSound.clip("audio/set" + i + ".mp3");
  }
  function view(id) {
    if (previous !== id) mmSound.stop();
    previous = id;
    const modes = {
      designer: ["Play ports", desk, "One note per MIDI cable, one run per stereo pair."],
      bench: [
        "Play keys",
        () => solo(0, "studio.wav"),
        "Saved six-voice USB return. No board required.",
      ],
      results: [
        "Play keys",
        () => solo(0, "studio.wav"),
        "Pico recording. Isolate keys, effects or a test tone below.",
      ],
      concert: [
        "Hear cue",
        () => concert.audition(),
        "Afterglow · local render from the selected cue.",
      ],
      roles: ["Play role", roles, "Jumper sonification · device rises, host falls, ROM resolves."],
      hub: [
        "Play hub",
        () => hubClock(),
        "Open streams play in layers. Idle ports pluck in socket order.",
      ],
      weact: ["Play set", () => set(cover), "Choose a cover to hear its Studio recording on RP2040."],
      timing: [
        "Play attacks",
        () => timing(),
        "D–A–C–D at measured delays. Idle left, busy right. Live pitches stay private.",
      ],
      sessions: [
        "Play take",
        () => reconnect(),
        "Glass Tide · local render. Select a gap to hear across it.",
      ],
      solo: [
        "Play chord",
        () => $("solo-phrase").click(),
        "The keyboard and chord use the plotted WASM samples.",
      ],
    };
    const [label, action, help] = modes[id];
    cue.textContent = help;
    mmSound.configure(label, action, help, () => id !== "solo" || !$("solo-phrase").disabled);
  }
  new MutationObserver(() => {
    if (previous === "solo") view("solo");
  }).observe(document.getElementById("solo-phrase"), {
    attributes: true,
    attributeFilter: ["disabled"],
  });
  return {
    view,
    timing,
    reconnect,
    roles,
    streams(row, ports, tick) {
      streams = row.active;
      gear = ports;
      if (tick && page === "hub" && mmSound.enabled) hubClock(2, true);
    },
    cover(i) {
      cover = i;
      if (page === "weact") set(i);
    },
  };
})();
