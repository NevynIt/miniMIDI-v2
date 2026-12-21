// Runs at the end of each HTML document. Device controls remain independent.
((kind, clips) => {
  if (window.frameElement?.soloModel) return;
  const sound = window.mmSound;
  const $ = (id) => document.getElementById(id);
  const clip = (name) => sound.clip(clips[name]);
  const keys = [60, 64, 67, 71];
  const chord = () => sound.score(keys.map((key, i) => [key, i * 0.035, 0.85, 0.085, "triangle"]));
  const setup = (label, play, help) => sound.configure(label, play, help);
  if (kind === "studio" || kind === "ensemble") {
    const byTab = { synth: 1, sequencer: 2, patchbay: 3, lua: 4, home: kind === "studio" ? 5 : 0 };
    const titles = ["First Light", "Glass Tide", "Night Train", "Night Ferry", "Tide", "Afterglow"];
    function tab(name) {
      sound.stop();
      const id = byTab[name] ?? byTab.home;
      setup(
        "Play sample",
        () => clip("set" + id),
        "Studio recording · " + titles[id] + ". Preview only. Current edits stay in place.",
      );
    }
    tab(document.querySelector("#deck nav a[aria-current]")?.hash.slice(1));
    Ensemble.onPage(tab);
    // Keep audition transport independent of the simulator and of Web Serial.
    for (const id of ["panic", "simulate", "plug", "listen", "testSpeaker", "goShow", "halt"])
      $(id)?.addEventListener("click", sound.stop);
    $("home")?.addEventListener("click", (e) => {
      if (e.target.closest(".set")) sound.stop();
    });
  } else if (kind === "apc") {
    let source = 0;
    function trace(row, single = false) {
      source = row;
      const routes = edit(4, row, 0);
      const dial = (n) => edit(7, n, 0);
      const events = [];
      for (let d = 0; d < 7; ++d) {
        if (!(routes & (1 << d)) || (d < 2 && !audio)) continue;
        const level = d < 2 ? dial(4 * d + 2) / 127 : 0.75;
        const patch = d < 2 ? dial(4 * d) : 0;
        const depth = d < 2 ? dial(4 * d + 1) / 127 : 0.1;
        const voice = ["triangle", "sine", "triangle", "sine"][patch];
        const pan = d === 0 ? -0.38 : d === 1 ? 0.38 : 0;
        const base = d === 0 ? 60 : d === 1 ? 48 : [55, 59, 62, 64, 67][d - 2];
        const fx = dial(3),
          send = dial(7) / 127;
        for (const [j, key] of (single ? [0] : [0, 4, 7, 12]).entries()) {
          const t = j * 0.16,
            note = key + base + (patch === 2 ? 12 : 0);
          events.push([note, t, 0.45, 0.07 * level, voice, pan]);
          if (d >= 2) continue;
          events.push([note + 12, t, 0.28, 0.036 * depth * level, "sine", pan]);
          if (fx === 1 || fx === 2) {
            for (let repeat = 1; repeat <= (fx === 1 ? 2 : 5); ++repeat)
              events.push([
                note,
                t + repeat * (fx === 1 ? 0.25 : 0.07),
                0.46,
                (0.036 * level * send) / repeat,
                voice,
                -pan,
              ]);
          } else if (fx === 3) events.push([note, t, 0.39, 0.025 * level * send, "sawtooth", pan]);
        }
      }
      sound.score(events);
      if (!events.length && sound.enabled) $("result").textContent = src[row] + " → No audible route";
    }
    // Read the existing WASM router and knob state. Never emit real MIDI here.
    window.mmTrace = (i) => trace(i, true);
    $("knobs").addEventListener("click", (e) => {
      if (e.target.closest("button") && !live) trace(source, true);
    });
    setup(
      "Play route",
      () => trace(source),
      "Browser sketch of the selected row, routed voices and knob values.",
    );
  } else if (kind === "solo") {
    setup(
      "Play chord",
      () => clip("solo"),
      "Soft Keys · local MIDI and Lua render. Connect Solo for board control.",
    );
  } else if (kind === "duet" || kind === "guide") {
    setup("Play Duet", () => clip("duet"), "Duet · recorded USB synth and effects.");
  } else if (kind === "pocket") {
    setup("Play chord", chord, "The four white keys from Play a chord, voiced in the browser.");
  } else if (kind === "lamp") {
    const lamp = (on) => sound.score((on ? [60, 67, 72] : [72, 67, 60]).map((v, i) => [v, i * 0.13]));
    $("on").addEventListener("click", () => lamp(true));
    $("off").addEventListener("click", () => lamp(false));
    setup(
      "Play On / Off",
      () => sound.score([60, 67, 72, 72, 67, 60].map((v, i) => [v, i * 0.14])),
      "The LED commands as a rising and falling phrase.",
    );
  } else if (kind === "role") {
    setup(
      "Play ports",
      () => sound.score(keys.map((v, i) => [v, 0.16 * i])),
      "One ascending note for each of the four MIDI ports.",
    );
  } else {
    setup("", null, "Enable sound, then use the recording's play control.");
  }
})("studio" /*PAGE_KIND*/, {} /*PAGE_AUDIO*/);
