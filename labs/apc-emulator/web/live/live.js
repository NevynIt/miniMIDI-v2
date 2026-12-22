(async () => {
  "use strict";
  const $ = (q) => document.querySelector(q),
    apc = $("apc-key-25"),
    root = apc.shadowRoot;
  const audio = ApcPreview(0.86),
    m = await LivePanel();
  m._init();
  const state = (field, i = 0) => m._state(field, i),
    text = (i) => m.UTF8ToString(m._text(i));
  const range = (n) => Array.from({ length: n }, (_, i) => i);
  const names = ["Kit", "Bass", "Reed", "Pad", "Lead", "Bell", "Pluck", "Organ"];
  const drums = ["Kick", "Clap", "Hat", "Rim", "Tom", "Bell", "Wood", "Crash"];
  const pitchNames = ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"];
  const inputs = ["Keys", "Guest", "Seq", "USB", "Pads"],
    buses = ["Main", "Cue", "Print", "X in", "Y in"];
  const colors = ["#fa6369", "#f79844", "#36c19c", "#aa86fb", "#4faff4", "#f383c7", "#e8c639", "#46cdd2"];
  const pages = [
    "MIDI",
    "Audio",
    "Mixer",
    "Scenes",
    "Steps",
    "Play",
    "Voice",
    "Files",
    "FX",
    "Macros",
    "Edit",
    "32 steps",
    "Pages",
    "Name",
  ];
  const modes = ["Clip Stop", "Solo", "Mute", "Rec Arm", "Select"],
    banks = ["Volume", "Pan", "Send X", "Device", "Send Y"];
  const programs = ["Square", "Bass", "Reed", "Pad", "Saw", "Chime", "Pulse", "Organ"];
  const drumModes = ["8 × 4", "32 × 1", "16 × 4", "8 × 8"];
  const effects = [
    ["Bypass", "Chord", "Octave", "Fifth", "Soft"],
    ["Bypass", "Filter", "Drive", "Chop", "Lo-fi"],
  ];
  const intro = [
    "Each row is a player. Tap a pad to connect it to a part. Shift + pad inspects the route. The keys follow these cables, even if you select another part.",
    "Route a part to an output. X and Y return to Main. Shift + pad selects a cable for FX. Open Mixer to listen without repatching.",
    "Select a connection without changing it. The first three side buttons monitor Main, Cue or Print. Use the knobs to shape the mix.",
    "Launch one pattern or use the right buttons for a scene. Changes land at the next bar. Shift + pad selects silently. Empty slots keep playing.",
    "Four steps per column follow playback. When stopped, pick a beat below. Tap a step, or hold it and play a key. The lowest right button opens the longer editor.",
    "Top row picks the kit. The first four right buttons choose a layout. In either layered layout hold the current kit for louder hits.",
    "Choose a part across the top and a sound on row two. The last three rows set tone, attack and release. Device knobs adjust the selected part.",
    "Top row saves to a named slot. Row two loads the full set. Row three restores music and tempo while keeping the current sound and routing.",
    "Choose a part and a port. Set the source effect on row three and destination effect on row four. Dry skips only the source effect.",
    "Capture the current setup on row two. Recall it on row one. Row three selects a program. The bottom row sets tempo.",
    "Choose an action, then a step or pattern. On Scenes, the right buttons target a whole row. Paste and Clear require a second tap.",
    "Top row selects a part. The other four rows hold 32 steps. Hold a step and play a key. The lowest right button returns to the overview.",
    "Tap a lit pad to choose a page. Tap Shift alone to go back. Hold Shift with a printed control to change what it does.",
    "Enter up to 12 characters. DEL erases, ESC cancels and OK saves. Replacing an occupied slot needs a second OK.",
  ];
  const coord = (i) => (4 - Math.floor(i / 8)) * 8 + (i % 8);
  const note = (i) => (i < 40 ? coord(i) : i < 48 ? 64 + i - 40 : i < 53 ? 82 + i - 48 : i === 53 ? 91 : 93);
  function put(node, value) {
    if (node.textContent !== String(value)) node.textContent = value;
  }
  const selected = (b, v) => {
    if (b.getAttribute("aria-pressed") !== String(v)) b.setAttribute("aria-pressed", String(v));
  };
  // The actual APC, the virtual controls and the toolbar can overlap. Send
  // one press and release it only after the final owner lets go. Each cable
  // has its own note space. CC64 gets a separate slot from piano note 64.
  const owners = new Uint8Array(257);
  const virtual = 1,
    physical = 2,
    toolbar = 4;
  function input(port, status, n, v, owner) {
    const type = status & 240;
    const pedal = port === 0 && type === 176 && n === 64;
    if (pedal || (port < 2 && (type === 144 || type === 128))) {
      const id = pedal ? 256 : port * 128 + n;
      const down = pedal ? v >= 64 : type === 144 && v > 0;
      const was = owners[id];
      owners[id] = down ? was | owner : was & ~owner;
      if (owner === physical) mirror(id, down);
      if (down ? was & ~owner : owners[id] || !(was & owner)) return;
    }
    if (type === 176 && n === 123) clearContacts();
    m._input(port, status, n, v);
  }
  const click = (n) => {
    input(1, 144, n, 127, toolbar);
    input(1, 128, n, 0, toolbar);
  };
  function chord(n) {
    input(1, 144, 98, 127, toolbar);
    click(n);
    input(1, 128, 98, 0, toolbar);
  }
  const button = (parent, name, act) => {
    const el = document.createElement("button");
    el.textContent = name;
    el.type = "button";
    el.onmousedown = (e) => e.preventDefault();
    el.onclick = () => {
      act();
      paint();
    };
    parent.append(el);
    return el;
  };
  const navs = pages.slice(0, 12).map((label, i) =>
    button($("#views"), label, () => {
      m._page(i);
      if (state(44) >= 0) focus();
    }),
  );
  navs[4].after(navs[11]);
  const strip = names.map((name, i) => {
    const b = button($("#strip"), name, () => m._selectTrack(i));
    b.style.setProperty("--c", colors[i]);
    return b;
  });
  const ticks = range(32).map(() => $("#ticks").appendChild(document.createElement("i")));
  const css = document.createElement("style");
  css.textContent = `
 .caption{position:absolute;z-index:3;inset:0;display:grid;place-content:center;font:700 1.08cqw/1.1 Arial,sans-serif;letter-spacing:0;text-transform:none;color:#111;white-space:pre;text-shadow:0 0 .24cqw #fff9}
 .caption.dark{color:#fff;text-shadow:0 1px 3px #000,0 0 2px #000}
 .track .cap{display:grid;place-content:center;font-size:.98cqw;color:#1c1c22}
 .knob .legend{font-size:1.04cqw;letter-spacing:0;text-transform:none}
 :host([data-blind]) :is(.knob .legend,.key .legend,.octave){display:none}
 .pad.mark .cap{outline:.2cqw solid white;outline-offset:-.2cqw}
 .pad.selected .cap{box-shadow:0 0 0 .11cqw #fff9}
 .deck .pad:not([data-led]) .cap{background:#414349}
 .scene[data-led] .legend{color:#94ffbd}
 [data-midi] .cap,.key[data-midi]{outline:max(2px,.27cqw) solid #fb6550;outline-offset:-.16cqw}
 button[data-midi] .cap{transform:translateY(.15cqw)}
 .key[data-midi]{background:linear-gradient(#c0bdbd,#ffdbcc);color:#111}
 .black[data-midi]{background:#70332f;color:white}
 @container(max-width:780px){.caption{font-size:1.32cqw}.knob .legend{font-size:1.19cqw}}
 `;
  root.append(css);
  const pads = [...root.querySelectorAll(".pad")].map((b) => ({
    b,
    label: b.appendChild(document.createElement("span")),
  }));
  const tracks = [...root.querySelectorAll(".track .cap")],
    knobs = [...root.querySelectorAll(".knob .legend")];
  const keys = [...root.querySelectorAll(".key")];
  const contacts = new Map(
    [...root.querySelectorAll("[data-note]")].map((b) => [128 + Number(b.dataset.note), b]),
  );
  contacts.set(256, root.querySelector(".sustain"));
  let visibleBase = 48;
  function mirror(id, down) {
    // Display incoming contact without synthesising a second MIDI message.
    const b = id < 128 ? keys[id - visibleBase] : contacts.get(id);
    b?.toggleAttribute("data-midi", down);
  }
  function clearContacts() {
    owners.fill(0);
    for (const b of root.querySelectorAll("[data-midi]")) b.removeAttribute("data-midi");
  }
  for (const [id, items] of [
    ["#trackMode", modes],
    ["#bank", banks],
  ])
    items.forEach((v, i) => $(id).add(new Option(v, i)));
  $("#trackMode").onchange = (e) => {
    chord(82 + Number(e.target.value));
    paint();
  };
  $("#bank").onchange = (e) => {
    const desired = Number(e.target.value);
    if (desired !== state(3)) {
      chord(desired === 4 ? 70 : 68 + desired);
      if (desired === 4 && state(3) !== 4) chord(70);
    }
    paint();
  };
  let outs = null,
    lastSave = 0;
  const historyKey = "minimidi.apc.live.1.",
    stride = m._stride();
  const file = (i) => m.HEAPU8.subarray(m._saves() + i * stride, m._saves() + (i + 1) * stride);
  for (let i = 0; i < 8; i++) {
    try {
      const value = localStorage.getItem(historyKey + i);
      if (!value) continue;
      const data = atob(value);
      if (data.length !== stride && data.length !== m._oldStride()) continue;
      file(i).set(Uint8Array.from(data, (c) => c.charCodeAt(0)));
      m._validate(i);
    } catch {
      put($("#storage"), "Storage unavailable · session only");
    }
  }
  function store() {
    if (lastSave === state(18)) return;
    lastSave = state(18);
    const i = state(19);
    try {
      localStorage.setItem(historyKey + i, btoa(String.fromCharCode(...file(i))));
      put($("#storage"), "Saved locally · " + text(i));
    } catch {
      put($("#storage"), "Storage unavailable · session only");
    }
  }
  const leds = Array(55).fill(-1);
  function actions(id, items, active, key) {
    const area = $(id);
    if (area.dataset.key !== key) {
      area.replaceChildren();
      items.forEach(([label, action]) => button(area, label, action));
      area.dataset.key = key;
    }
    [...area.children].forEach((el, i) => selected(el, i === active));
  }
  const captions = $("#captions");
  const labelKey = "minimidi.apc.live.labels";
  captions.checked = !["#kit", "#notes"].includes(location.hash);
  try {
    const saved = localStorage.getItem(labelKey);
    if (saved === "on" || saved === "off") captions.checked = saved === "on";
  } catch {}
  function showLabels() {
    const on = captions.checked;
    document.body.classList.toggle("blind", !on);
    apc.toggleAttribute("data-blind", !on);
    for (const b of root.querySelectorAll("button")) {
      if (on) b.title = b.getAttribute("aria-label") || "";
      else b.removeAttribute("title");
    }
  }
  showLabels();
  function paint() {
    apc.setKeyLights(new Uint8Array(m.HEAP16.buffer, m._keyLights(Number($("#source").value)), 73));
    if (visibleBase !== 48 + apc.octave * 12) {
      visibleBase = 48 + apc.octave * 12;
      keys.forEach((b, i) => {
        b.toggleAttribute("data-midi", !!(owners[visibleBase + i] & physical) && visibleBase + i < 128);
        if (!captions.checked) b.removeAttribute("title");
      });
    }
    const [
      page,
      previous,
      mode,
      bank,
      t,
      row,
      beat,
      slot,
      audioRoute,
      drum,
      edit,
      confirm,
      shift,
      running,
      recording,
      master,
      bpm,
      monitor,
      ,
      ,
      armed,
      panic,
      k,
      kit,
      layer,
    ] = range(25).map((i) => state(i));
    const part = names[t],
      port = (audioRoute ? buses : inputs)[row],
      fileNames = range(8).map(text);
    const title = [
      inputs[row] + " → " + part,
      part + " → " + buses[row],
      buses[monitor] + " monitor",
      part + " · " + String.fromCharCode(65 + slot),
      "Beat " + (beat + 1) + " of 8",
      "Kit " + (kit + 1) + " · " + drumModes[drum],
      part + " · " + (t ? programs[state(31, t)] : "Kit " + (kit + 1)),
      fileNames.filter(Boolean).length + " of 8 saved",
      audioRoute ? part + " → " + port : port + " → " + part,
      "Mix snapshots",
      "Edit " + (state(26) < 0 ? "" : "· Copied"),
      part + " · " + String.fromCharCode(65 + slot),
      pages[previous],
      text(8) + "_",
    ][page];
    const ctx =
      page === 8
        ? m._scope(row, t, 1) + " source taps · " + m._scope(row, t, 0) + " incoming"
        : page === 7
          ? "Save · Full · Music"
          : page === 13
            ? "Slot " + (state(25) + 1) + " · " + text(8).length + "/12"
            : page === 4 || page === 11
              ? "Pattern " + String.fromCharCode(65 + slot) + " · " + (k + 1) + "/32"
              : page === 5 && drum >= 2 && layer >= 0
                ? "Upper velocity layer"
                : modes[mode] + " · " + banks[bank];
    put($("#view"), pages[page] + (monitor ? " · " + buses[monitor] : ""));
    const axes = [
      "",
      "",
      "",
      "",
      "",
      drum === 1
        ? "32 sounds · one velocity"
        : drum === 2
          ? "Pairs · soft on the left, loud on the right"
          : "Each block · bottom left to right, then top left to right",
      "Part · program · tone · attack · release",
      "Slots 1–8 · save · full set · music only",
      "Part · port · source · destination · tap",
      "Recall · capture · program · tempo",
      "Choose an edit, then touch its target",
      part + " · 32 steps, left to right",
      "Choose a page",
      "Name the set",
    ];
    $("#strip").hidden = page > 4;
    $("#axis").hidden = page <= 4;
    put($("#axis"), axes[page]);
    put(
      $("#part"),
      [7, 10, 12, 13].includes(page)
        ? ""
        : page === 5
          ? "Kit " + (kit + 1)
          : page === 9
            ? bpm + " BPM"
            : t + 1 + " " + part,
    );
    const clips = range(8).map((i) => state(41, i));
    const pending = range(8).map((i) => state(42, i));
    const slots = range(8).map((i) => state(43, i));
    $("#clipHint").hidden = mode !== 0;
    put(
      $("#clipHint"),
      clips.includes(2)
        ? "Blinking · tap again to cancel before the next bar"
        : "■ Stop · ▶ Restart · … Cancel",
    );
    put($("#title"), title);
    $("#stepLights").hidden = page !== 4 && page !== 11;
    $("#brightness").value = state(45);
    put($("#context"), state(44) >= 0 ? "Keys → " + names[state(44)] + " · " + ctx : ctx);
    put(
      $("#help"),
      shift
        ? "Hold Shift and use the five side buttons for track modes or the eight bottom buttons for arrows and knob modes."
        : (page === 4 || page === 11) && t === 0
          ? "Hold a key to find its hits. Velocity follows each drum as its colour changes. Octave applies to melodic parts."
          : page === 11
            ? "Top row selects the instrument. Hold a key. Exact notes stay bright, other octaves pulse and unrelated notes dim."
            : intro[page],
    );
    put(
      $("#result"),
      panic
        ? "Panic · Play to resume"
        : (edit >= 0 ? ["Copy", "Paste", "Clear"][edit] + " · " : "") +
            (text(9) ||
              (page === 4 || page === 11
                ? t
                  ? "Shift + step to listen. Hold a step and play a key to set its note."
                  : "Shift + step to listen. Hold a drum step to hear individual hits with the lit side buttons."
                : "Tap Shift to choose a page.")),
    );
    $("#trackMode").value = mode;
    $("#bank").value = bank;
    if (document.activeElement !== $("#tempo")) $("#tempo").value = bpm;
    $("#level").value = master;
    put($("#vol"), master);
    put($("#play"), running ? "Ⅱ Pause" : "▶ Play");
    selected($("#record"), !!recording);
    selected($("#panic"), !!panic);
    put(
      $("#clock"),
      String(1 + Math.floor(k / 16)).padStart(2, "0") + "." + String(1 + (k % 16)).padStart(2, "0"),
    );
    ticks.forEach((el, i) => el.classList.toggle("on", i === k && !!running));
    strip.forEach((b, i) => {
      const current = pending[i] >= 0 ? pending[i] : slots[i];
      const label = ["Stopped", "Playing", pending[i] === -2 ? "Stopping" : "Queued"][clips[i]];
      const info = state(37, i) ? "Muted" : label;
      const mark = page === 3 ? (m._populated(i) ? info : "Empty") : "";
      if (b.dataset.second !== mark) {
        b.dataset.second = mark;
        b.textContent = names[i];
        if (mark) b.appendChild(document.createElement("small")).textContent = mark;
      }
      b.toggleAttribute("data-waiting", clips[i] === 2);
      selected(b, t === i);
      b.classList.toggle("off", !!state(37, i));
      b.title =
        names[i] + " · " + String.fromCharCode(65 + current) + " · " + info + " · select track " + (i + 1);
    });
    navs.forEach((b, i) => selected(b, page === i));
    let choices = [],
      active = -1;
    if (page === 5) {
      choices = drumModes.map((name, i) => [name, () => click(82 + i)]);
      active = drum;
    }
    if (page === 2) {
      choices = buses.slice(0, 3).map((name, i) => [name, () => m._monitor(i)]);
      active = monitor;
    }
    if (page === 4 || page === 11) {
      choices = ["Overview", "32 steps", "◀ Pattern", "Pattern ▶"].map((name, i) => [
        name,
        () => (i < 2 ? m._page(i ? 11 : 4) : chord(64 + i)),
      ]);
      active = page === 4 ? 0 : 1;
    }
    if (page === 0 || page === 1)
      choices = [
        ["Inspect FX", () => m._page(8)],
        ["Mixer", () => m._page(2)],
      ];
    actions("#choices", choices, active, String(page));
    const extra = [];
    if (monitor && page !== 2) extra.push(["Monitor Main", () => m._monitor(0)]);
    if (page === 3 || page === 4 || page === 11) {
      for (const [i, name] of ["Copy", "Paste", "Clear"].entries())
        extra.push([
          name,
          () => {
            m._page(10);
            click(coord(i));
          },
        ]);
      if (edit >= 0) extra.push(["Cancel", () => m._page(page)]);
    }
    if (page === 13) extra.push(["Cancel", () => click(13)]);
    actions("#inspector", extra, edit, page + "-" + edit + "-" + monitor);
    const caption = captions.checked;
    const labels = (i) => {
      const r = Math.floor(i / 8),
        c = i % 8,
        v = m._padValue(i);
      if (page < 3)
        return (
          (page ? buses : inputs)[r] +
          "\n" +
          (v & 2 ? "Dry" : v & 1 ? (page === 2 ? state(27, c) : "●") : "·")
        );
      if (page === 3) {
        const queued = pending[c] === r || (pending[c] === -2 && slots[c] === r);
        const mark = queued
          ? "… "
          : slots[c] === r && clips[c] === 1
            ? "▶ "
            : slots[c] === r && state(36, c)
              ? "■ "
              : "";
        return mark + String.fromCharCode(65 + r) + " " + (c + 1);
      }
      if (page === 4) return r < 4 ? String(beat * 4 + r + 1) : "Beat " + (c + 1);
      if (page === 11) {
        if (!r) return names[c];
        if (!v) return String(i - 7);
        const n = v >> 7;
        const sound = t ? pitchNames[n % 12] + (Math.floor(n / 12) - 1) : drums[n];
        return i - 7 + " " + sound + "\nv" + (v & 127);
      }
      if (page === 5) return r ? Math.floor(v / 128) + 1 + "\n" + (v % 128) : "Kit " + (c + 1);
      if (page === 6)
        return r < 2
          ? !r
            ? names[c]
            : t
              ? programs[c]
              : "Kit " + (c + 1)
          : ["Tone", "Atk", "Rel"][r - 2] + "\n" + ((c + 1) * 16 - 1);
      if (page === 7)
        return !r
          ? "Save " + (c + 1)
          : r <= 2 && fileNames[c]
            ? (r === 1 ? "Full" : "Music") + "\n" + fileNames[c].slice(0, 6)
            : i === 39
              ? "Back"
              : "";
      if (page === 8)
        return !r
          ? names[c]
          : r === 1
            ? (audioRoute ? buses : inputs)[c] || ["MIDI", "Audio"][c - 5] || ""
            : r <= 3 && c < 5
              ? (r === 2 ? "From" : "To") + "\n" + effects[audioRoute][c]
              : i === 32
                ? "Dry"
                : i === 33
                  ? "FX"
                  : i === 39
                    ? "Back"
                    : "";
      if (page === 9)
        return r === 0
          ? "Load " + (c + 1)
          : r === 1
            ? "Save " + (c + 1)
            : r === 2
              ? t
                ? programs[c]
                : "Kit " + (c + 1)
              : r === 4
                ? (bpm === 80 + 8 * c ? "● " : "") + String(80 + 8 * c) + "\nBPM"
                : "";
      if (page === 10) return ["Copy", "Paste", "Clear"][i] || (i === 39 ? "Cancel" : "");
      if (page === 12) return i < 12 ? pages[i] : "";
      return { 8: "DEL", 13: "OK", 27: "ESC", 32: "Space" }[v] || String.fromCharCode(v);
    };
    for (let i = 0; i < 55; i++) {
      const code = m._led(i),
        n = note(i);
      if (leds[i] !== code) {
        const packet = [code >> 8, n, code & 127];
        apc.receive(apc.ports.feedback, packet);
        if (outs)
          try {
            outs.send(packet);
          } catch {
            detach("MIDI output lost");
          }
        leds[i] = code;
      }
      if (i < 40) {
        const { b, label } = pads[i],
          c = i % 8;
        const value = labels(i);
        put(label, caption ? value : "");
        const dark = !(code & 127) || code >> 8 < 148 || [5, 49, 37, 53].includes(code & 127);
        label.className = "caption" + (dark ? " dark" : "");
        const tooltip =
          (page < 4 ? names[c] + " · " : "") +
          value.replace("\n", " ") +
          (page === 7 && i < 24 ? " · " + fileNames[c] : "");
        if (caption && tooltip !== b.title) b.title = tooltip;
        if (b.getAttribute("aria-label") !== (tooltip || "Unused pad " + (i + 1))) {
          b.setAttribute("aria-label", tooltip || "Unused pad " + (i + 1));
        }
        b.classList.toggle("mark", caption && page <= 2 && i === row * 8 + t);
        b.classList.toggle("selected", caption && page <= 4 && c === t && (page !== 4 || i < 32));
      }
    }
    tracks.forEach((cap, i) => {
      const empty = !m._populated(i);
      const label = empty ? "Empty track" : clips[i] === 2 ? "Cancel" : clips[i] === 1 ? "Stop" : "Restart";
      const symbol = mode === 0 && !shift ? (empty ? "–" : ["▶", "■", "…"][clips[i]]) : String(i + 1);
      put(cap, caption ? symbol : "");
      const b = cap.closest("button");
      const title = shift
        ? ["Up", "Down", "Left", "Right", "Volume", "Pan", "Send", "Device"][i]
        : (mode === 0 ? label : modes[mode]) + " · " + names[i];
      if (caption && b.title !== title) b.title = title;
      if (b.getAttribute("aria-label") !== title) b.setAttribute("aria-label", title);
    });
    knobs.forEach((legend, i) => {
      const label =
        i === 7 ? "Main" : bank === 3 ? ["Tone", "Atk", "Rel", "Level", "Pan", "X", "Y"][i] : names[i];
      const vol =
        i === 7
          ? master
          : state(
              bank === 3 ? [32, 33, 34, 27, 28, 29, 30][i] : [27, 28, 29, 0, 30][bank],
              bank === 3 ? t : i,
            );
      put(legend, caption ? label + " " + vol : "");
    });
    store();
  }
  function send(port, bytes, owner = virtual) {
    if (bytes.length === 2 && (bytes[0] & 240) === 192) bytes = [bytes[0], bytes[1], 0];
    if (bytes.length !== 3) return;
    input(port, ...bytes, owner);
    if (port === 1 && bytes[1] === 81) audio.clear();
    paint();
  }
  const reset = () => {
    clearContacts();
    m._resetKeys();
    apc.releaseAll();
    audio.clear();
    paint();
  };
  window.addEventListener("blur", reset, true);
  document.addEventListener(
    "visibilitychange",
    () => {
      if (document.hidden) reset();
    },
    true,
  );
  apc.addEventListener(
    "keydown",
    (e) => {
      if (e.code === "Escape") reset();
    },
    true,
  );
  root.addEventListener("pointercancel", reset, true);
  const keySource = $("#source");
  keySource.onchange = () => {
    reset();
    focus();
  };
  apc.addEventListener("midioutput", ({ detail }) =>
    send(detail.portId === apc.ports.panel ? 1 : Number(keySource.value), detail.bytes),
  );
  const focus = () => apc.focus({ preventScroll: true });
  // Shift may already be down before the APC receives keyboard focus.
  // Bracket that pointer press only. The MIDI pad still owns its release.
  let assistedShift = false;
  root.addEventListener(
    "pointerdown",
    (e) => {
      if (
        e.shiftKey &&
        !state(12) &&
        e.button === 0 &&
        e.target.closest(".pad") &&
        (state(0) === 4 || state(0) === 11)
      ) {
        assistedShift = true;
        input(1, 144, 98, 127, toolbar);
      }
    },
    true,
  );
  root.addEventListener("pointerdown", () => {
    if (assistedShift) {
      assistedShift = false;
      input(1, 128, 98, 0, toolbar);
      paint();
    }
  });
  $("#focus").onclick = focus;
  apc.addEventListener("focusin", () => put($("#focus"), "Keyboard on"));
  apc.addEventListener("focusout", () => put($("#focus"), "Enable keyboard"));
  $("#guide").onclick = () => $("#manual").showModal();
  $("#close").onclick = () => $("#manual").close();
  $("#roles").onchange = async (e) => {
    const file = e.target.files[0];
    if (!file) return;
    e.target.value = "";
    const result = $("#roleResult");
    try {
      if (file.size < 70 || file.size > 72) throw Error();
      const record = (await file.text()).replace(/\r?\n$/, "");
      if (record.length !== 70 || /[^ -~]/.test(record)) throw Error();
      m.HEAPU8.set(
        Uint8Array.from(record, (c) => c.charCodeAt(0)),
        m._roleRecord(),
      );
      const loaded = m._loadRoles();
      if (loaded < 0) throw Error();
      put(result, loaded ? "Kit roles loaded for this session." : "Stop playback and recording first.");
      paint();
    } catch {
      put(result, "Invalid role file. Existing roles kept.");
    }
  };
  for (const [id, n] of [
    ["#home", 98],
    ["#play", 91],
    ["#record", 93],
    ["#stop", 81],
  ]) {
    $(id).onclick = () => {
      click(n);
      if (n === 81) audio.clear();
      paint();
      focus();
    };
  }
  $("#panic").onclick = () => {
    chord(81);
    audio.clear();
    paint();
  };
  $("#tempo").onchange = (e) => {
    m._tempo(Number(e.target.value));
    e.target.value = state(16);
    paint();
  };
  $("#level").oninput = (e) => {
    m._mainLevel(Number(e.target.value));
    paint();
  };
  $("#brightness").onchange = (e) => {
    m._brightness(Number(e.target.value));
    paint();
  };
  $("#strike").onchange = (e) => {
    apc.velocity = Math.round(Math.max(1, Math.min(127, Number(e.target.value) || 96)));
    e.target.value = apc.velocity;
  };
  captions.onchange = () => {
    try {
      localStorage.setItem(labelKey, captions.checked ? "on" : "off");
    } catch {}
    showLabels();
    paint();
    focus();
  };
  let access,
    ins = [];
  function detach(message = "Virtual APC · offline engine") {
    for (const port of ins)
      if (port) {
        port.onmidimessage = null;
        port.close().catch(() => {});
      }
    ins = [];
    if (outs) {
      const old = outs;
      outs = null;
      try {
        for (let i = 0; i < 55; i++) old.send([144, note(i), 0]);
      } catch {}
      old.close().catch(() => {});
    }
    leds.fill(-1);
    put($("#connect"), "Connect MIDI");
    reset();
    put($("#status"), message);
  }
  const ports = ["APC keys", "APC panel", "Guest", "Panel lights"].map((label) => {
    const field = document.createElement("label");
    field.textContent = label;
    const select = field.appendChild(document.createElement("select"));
    $("#ports").append(field);
    return select;
  });
  function list(suggest = false) {
    ports.forEach((select, i) => {
      const current = select.value;
      select.replaceChildren(new Option("Off", ""));
      for (const port of (i === 3 ? access.outputs : access.inputs).values()) {
        if (port.state === "connected") select.add(new Option(port.name || port.id, port.id));
      }
      select.value = current;
      if (select.selectedIndex < 0) select.selectedIndex = 0;
    });
    if (!suggest || ports.some((s) => s.value)) return;
    // Only suggest a uniquely named mk2 pair. Never infer a cable from
    // enumeration order, which can put a different instrument first.
    const apcPorts = (map) =>
      [...map.values()].filter((p) => p.state === "connected" && /apc\s*key\s*25\s*mk\s*2/i.test(p.name));
    const second = (p) => /(?:midi(?:in|out)?|port)\s*2\b|\bpanel\b/i.test(p.name);
    const inputs = apcPorts(access.inputs),
      outputs = apcPorts(access.outputs).filter(second);
    if (inputs.length !== 2 || inputs.filter(second).length !== 1 || outputs.length !== 1) return;
    ports[0].value = inputs.find((p) => !second(p)).id;
    ports[1].value = inputs.find(second).id;
    ports[3].value = outputs[0].id;
  }
  $("#connect").onclick = async () => {
    try {
      if (!navigator.requestMIDIAccess) throw Error("Use Chrome or Edge over HTTPS for Web MIDI.");
      access = access || (await navigator.requestMIDIAccess({ sysex: false }));
      access.onstatechange = ({ port }) => {
        if (port.state === "disconnected" && [...ins, outs].some((p) => p && p.id === port.id))
          detach("Port disconnected · all held controls released");
        list();
      };
      list(true);
      $("#links").hidden = false;
    } catch (e) {
      put($("#status"), "MIDI unavailable · " + e.message);
    }
  };
  $("#apply").onclick = async () => {
    const ids = ports.map((p) => p.value),
      used = ids.slice(0, 3).filter(Boolean);
    if (used.length !== new Set(used).size) {
      put($("#status"), "Choose different ports for each input");
      return;
    }
    if (ids[3] && !ids[1]) {
      put($("#status"), "Select the panel input before enabling its LEDs");
      return;
    }
    detach();
    try {
      ins = ids.slice(0, 3).map((id) => access.inputs.get(id));
      for (const [i, p] of ins.entries())
        if (p) {
          await p.open();
          p.onmidimessage = (e) => {
            if (!document.hidden) send(i, e.data, physical);
          };
        }
      const output = access.outputs.get(ids[3]);
      if (output) {
        await output.open();
        outs = output;
      }
      leds.fill(-1);
      paint();
      $("#links").hidden = true;
      put(
        $("#connect"),
        outs && ins[0] && ins[1] ? "APC linked" : used.length ? "MIDI ports" : "Connect MIDI",
      );
      put(
        $("#status"),
        used.length
          ? used.length + " MIDI input(s) · " + (outs ? "panel feedback on" : "virtual lights only")
          : "Virtual APC · offline engine",
      );
    } catch (e) {
      detach("Could not open MIDI · " + e.message);
    }
  };
  $("#disconnect").onclick = () => {
    detach();
    $("#links").hidden = true;
  };
  $("#hide").onclick = () => {
    $("#links").hidden = true;
  };
  window.addEventListener("pagehide", () => detach());
  const pump = audio.stream((blocks) => {
    const offset = m._render(blocks) / 2;
    return m.HEAP16.subarray(offset, offset + 128 * blocks);
  }, 8);
  if (location.hash === "#pads") {
    m._page(5);
    focus();
  } else if (["#kit", "#notes", "#brightness"].includes(location.hash)) {
    m._page(11);
    m._selectTrack(location.hash === "#kit" ? 0 : 2);
    if (location.hash === "#brightness") m._brightness(1);
    focus();
  }
  put($("#status"), "Virtual APC · offline engine");
  paint();
  setInterval(pump, 8);
  let last = 0;
  function update(time) {
    if (time - last > 46) {
      paint();
      last = time;
    }
    requestAnimationFrame(update);
  }
  requestAnimationFrame(update);
})().catch((err) => {
  document.querySelector("#status").textContent = err.message;
  console.error(err);
});
