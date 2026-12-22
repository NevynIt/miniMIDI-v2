// Independent page factories. Only temporary selections and gestures live
// here. All notes, patterns, cables, faders and transport belong to the host.
(() => {
  "use strict";
  const list = (n, fn) => Array.from({ length: n }, (_, i) => fn(i));
  const cap = (v, min = 0, max = 127) => Math.min(max, Math.max(min, v));
  const pitchName = n => ["C","C♯","D","D♯","E","F","F♯","G","G♯","A","A♯","B"][n%12] + (Math.floor(n/12)-1);
  const number = n => String(n+1).padStart(2, "0");
  const white = 3, red = 4, amber = 8, gold = 12, green = 28, mint = 32, blue = 36, lilac = 48;
  const dim = 0x90, medium = 0x92, full = 0x96, pulse = 0x9a, blink = 0x9f;
  const colors = [mint, blue, lilac, amber, 56, gold, 52, 20];
  const pad = (label, tip, color, mode, press) => ({ label, tip, color, mode, press });
  const button = (label, lit, press, tip = label) => ({ label, lit, press, tip });
  const knob = (label, value, turn) => ({ label, value, turn });
  const info = (name, value, level) => ({ name, value, level });
  function strip(ctx, index, changes) {
    const { level, pan, mute, routes, name } = ctx.state.strips[index];
    const [key, value] = Object.entries(changes)[0];
    ctx.send({ type: "strip", index, level, pan, mute, routes, ...changes }, name + " · " + key + " " + value);
  }
  function mix(ctx, track, changes) {
    const { mute, swing, transpose, name } = ctx.state.tracks[track];
    const [key, value] = Object.entries(changes)[0];
    ctx.send({ type: "mix", track, mute, swing, transpose, ...changes }, name + " · " + key + " " + value);
  }
  function faders(ctx, pan = false) {
    return ctx.state.strips.map((s, i) => {
      const field = pan && i < 7 ? "pan" : "level";
      return knob(s.name, s[field], d => strip(ctx, i, { [field]: cap(s[field] + d) }));
    });
  }
  const trackButtons = ctx => ctx.state.tracks.map((t, i) =>
    button(t.name, ctx.track === i, () => ctx.focus(i), "Select " + t.name + " for editing and recording"));

  function patch() {
    let bank = 0, source = 0;
    const names = ["Open", "Live", "Delayed", "Pending", "Queued"];
    return { title: "Patchbay", draw(ctx) {
      const { state: s } = ctx;
      const first = bank * 5;
      const pads = list(40, i => {
        const r = first + Math.floor(i/8), c = i%8, v = s.routes[r]?.[c];
        if (v == null) return pad("—", "No endpoint", 0);
        const title = s.inputs[r] + " → " + s.outputs[c];
        return pad(s.inputs[r] + "\n" + s.outputs[c], title + " · " + names[v],
          [blue, green, mint, amber, gold][v], [dim, full, blink, pulse, medium][v], () => {
            source = r;
            ctx.send({ type: "route", row: r, col: c, on: v === 0 }, title);
          });
      });
      const choose = v => { bank = v; source = v * 5; };
      const tracks = [button("1–5", !bank, () => choose(0), "Show first five sources"),
        button("6–10", bank, () => choose(1), "Show next five sources"),
        s.online == null ? null : button("Out", s.online, () =>
          ctx.send({ type: "online", on: !s.online }, "Simulated Out"), "Toggle simulated Out availability"),
        ...list(5, i => button(s.inputs[first+i], first+i === source, () => { source = first+i; }, "Inspect row " + (i+1)))];
      return { pads, tracks, knobs: faders(ctx, ctx.shift),
        lead: "Route a source", sub: "Rows " + (first+1) + "–" + (first+5),
        help: "Each row sends to eight destinations. Tap to connect or cut. Use 1–5 and 6–10 below the pads to change rows.",
        hint: s.online == null ? "Green is live. A dash marks an unavailable pair. Buttons 4–8 inspect a row." :
          "Try Keys → Pad, then play Q. Green is live. Amber waits for Out. A cyan blink marks a delayed loop.",
        heading: s.inputs[source] + " →", info: s.outputs.map((name, c) =>
          info(name, names[s.routes[source][c]] ?? "—")) };
    }};
  }

  function patterns() {
    return { title: "Patterns", draw(ctx) {
      const { state: s, shift } = ctx;
      const first = shift ? 4 : 0;
      const pads = list(32, i => {
        const t = i%8, b = first + Math.floor(i/8), lane = s.tracks[t];
        const active = lane.slot === b, queued = lane.pending === b;
        const desc = lane.name + " · " + (b+1);
        return pad(lane.name + "\n" + number(b), desc + " · " + lane.slots[b] + " notes",
          queued ? amber : active ? green : lane.slots[b] ? colors[t] : blue,
          queued ? blink : active ? full : lane.slots[b] ? medium : dim, () => {
            ctx.focus(t);
            ctx.send({ type: "launch", track: t, slot: b }, desc);
          });
      });
      s.tracks.forEach((lane, i) => pads.push(pad(lane.mute ? "Muted" : "Mute", "Mute track " + lane.name,
        red, lane.mute ? full : dim, () => mix(ctx, i, { mute: !lane.mute }))));
      const tracks = list(8, i => button("All " + (i+1), s.tracks.every(t => t.slot === i),
        () => ctx.send({ type: "launch", track: -1, slot: i }, "Scene " + (i+1)), "Launch row " + (i+1) + " on every track"));
      return { pads, tracks, knobs: faders(ctx), lead: "Launch patterns", sub: s.playing ? "Next bar" : "Immediate",
        help: "Tap a pattern in any column. Green is current. Amber waits for the bar. Hold Shift for rows 5–8.",
        hint: "All 2 switches the entire band. The bottom pads mute individual tracks. Start a take in an empty slot.",
        heading: "Playing → queued", info: s.tracks.map(t =>
          info(t.name, (t.mute ? "Mute · " : "") + number(t.slot) + (t.pending >= 0 ? " → " + number(t.pending) : ""))) };
    }};
  }

  function consolePage(sends) {
    let panning = false;
    return { title: sends ? "Sends" : "Mixer", draw(ctx) {
      const { state: s } = ctx;
      const pan = panning !== ctx.shift;
      const fader = [100, 75, 50, 25];
      const pads = list(32, i => {
        const t = i%8, r = Math.floor(i/8), ch = s.strips[t];
        if (ch.empty) return pad("—", "Empty strip", 0);
        if (sends) {
          const label = (s.buses || ["Left", "Right", "Echo", "Room"])[r];
          const mask = 1 << r;
          if (!(ch.available & mask)) return pad("—", "Unavailable route", 0);
          return pad(ch.name + "\n" + label, ch.name + " → " + label,
            [mint, mint, amber, lilac][r], ch.routes & mask ? full : dim,
            () => strip(ctx, t, { routes: ch.routes ^ mask }));
        }
        const target = fader[r];
        return pad(ch.name + "\n" + target, ch.name + " · set level to " + target,
          ch.mute ? red : r === 0 ? gold : green, ch.level >= target ? full : ch.level > target-25 ? medium : dim,
          () => strip(ctx, t, { level: target }));
      });
      s.strips.forEach((s, i) => pads.push(s.empty || s.canMute === false ? pad("—", "No mute", 0) :
        pad(s.mute ? "Muted" : "Mute", "Mute " + s.name, red, s.mute ? full : dim,
          () => strip(ctx, i, { mute: !s.mute }))));
      const tracks = s.strips.map((s, i) => button(i < 7 ? "Center" : "Pan", i < 7 ? s.pan === 64 : pan,
        () => { if (i < 7) strip(ctx, i, { pan: 64 }); else panning = !panning; },
        i < 7 ? "Center " + s.name : "Latch pan on the encoders"));
      return { pads, tracks, knobs: faders(ctx, pan),
        lead: sends ? "Wire the mix" : "Balance the band", sub: pan ? "Pan" : "Level",
        help: sends ? "Switch Left, Right and two effect sends per column. A dash blocks invalid return paths." :
          "Tap a level in each column. Turn its knob for fine control from 0 to 127. The bottom pads toggle mute.",
        hint: "Hold Shift or tap Pan to pan the first seven strips. K8 always controls Main. Center resets one pan.",
        heading: pan ? "Pan · post-fader peaks" : "Level · post-fader peaks",
        info: s.strips.map((s, i) => info(s.name, s.mute ? "Muted" : !pan || i === 7 ? s.level :
          s.pan === 64 ? "Center" : (s.pan < 64 ? "L " : "R ") + Math.abs(s.pan-64), s.peak / 32768)) };
    }};
  }

  function command(track, lane, step, note, changes) {
    return { type: "step", track, slot: lane.slot, step, id: note?.id ?? 0,
      pitch: note?.pitch, velocity: note?.velocity ?? 96, gate: note?.gate ?? 85, chance: note?.chance ?? 100, ...changes };
  }
  const starter = [38, 62, 50, 36, 38, 42, 50, 69];
  const noteLabel = (t, i, note, takes) =>
    t.name + " · step " + (i+1) + (note ? " · " + pitchName(note.pitch) : "") + (takes ? " · live take" : "");
  const tempo = ctx => knob("BPM", ctx.state.bpm, d => {
    const bpm = cap(ctx.state.bpm + d, 20, 300);
    ctx.send({ type: "tempo", bpm }, bpm + " BPM");
  });

  function steps() {
    const pitches = [];
    let selected = 0;
    const held = [];
    return { title: "Steps", draw(ctx) {
      const { state: s, track: t } = ctx;
      const lane = s.tracks[t], current = lane.steps[selected];
      pitches[t] ??= lane.defaultPitch ?? starter[t];
      const editing = held.at(-1);
      const pads = s.tracks.map((lane, i) => pad(lane.name, "Edit " + lane.name, colors[i],
        t === i ? full : medium, () => ctx.focus(i)));
      function write(item, changes) {
        const { track, step, slot } = item;
        const target = s.tracks[track];
        item.edited = true;
        const a = command(track, { slot }, step, target.steps[step], changes);
        ctx.send(a, target.name + " · " + number(step) + " · " + (a.pitch < 0 ? "erase" : pitchName(a.pitch)));
      }
      lane.steps.forEach((note, i) => {
        const taken = lane.takes[i], playhead = s.playing && lane.step === i;
        const label = number(i) + (note ? "\n" + pitchName(note.pitch) + (note.count > 1 ? "+" : "") : "") +
          (taken ? " •" : "");
        pads.push(pad(label, noteLabel(lane, i, note, taken),
          playhead ? white : taken ? amber : note ? colors[t] : blue,
          playhead ? full : held.some(h => h.track === t && h.step === i) ? pulse : note || taken ? full : dim, () => {
            selected = i;
            const item = { slot: lane.slot, track: t, step: i, edited: ctx.shift };
            held.push(item);
            return cancelled => {
              held.splice(held.indexOf(item), 1);
              if (!cancelled && !item.edited) write(item, { pitch: note ? -1 : pitches[t] });
            };
          }));
      });
      function pitch(n, velocity) {
        if (editing) write(editing, velocity ? { pitch: n, velocity } : { pitch: n });
        pitches[editing?.track ?? t] = n;
      }
      const root = cap(Math.floor(((lane.defaultPitch ?? starter[t])-2)/12)*12 + 2, 0, 100);
      list(16, i => {
        const k = (i+8)%16, n = root + Math.floor(k/8)*12 + [0,2,3,5,7,9,10,11][k%8];
        pads.push(pad(pitchName(n), "Set pitch to " + pitchName(n), pitches[t] === n ? gold : lilac,
          pitches[t] === n ? full : k%8 === 0 ? medium : dim, () => pitch(n)));
      });
      function edit(label, key, initial, min, max, scale = 1) {
        const value = current?.[key] ?? initial;
        return knob(label, value, d => {
          const v = cap(value+d*scale, min, max);
          if (!current && !editing && key === "pitch") pitches[t] = v;
          else write(editing || { track: t, slot: lane.slot, step: selected },
            { pitch: current?.pitch ?? pitches[t], [key]: v });
        });
      }
      const knobs = [edit("Pitch", "pitch", pitches[t], 0, 127), edit("Velocity", "velocity", 96, 1, 127),
        edit("Gate %", "gate", 85, 5, 1600, 5), edit("Chance", "chance", 100, 1, 100),
        knob("Swing", lane.swing, d => mix(ctx, t, { swing: cap(lane.swing+d, 0, 95) })),
        knob("Transpose", lane.transpose, d => mix(ctx, t, { transpose: cap(lane.transpose+d,-48,48) })),
        knob("Step", selected+1, d => { selected = (selected+d+64)%16; }), ctx.shift ? tempo(ctx) : faders(ctx)[7]];
      return { pads, tracks: trackButtons(ctx), knobs, capture: (n, v) => {
        if (!editing) return false;
        pitch(n, v);
        return true;
      }, lead: lane.name + " · " + number(lane.slot), sub: "Step " + number(selected),
        help: "Top row selects a track. Tap steps 1–16 to add or erase. Hold a step and play a key to write its pitch and velocity.",
        hint: "The last two rows choose the next pitch. Shift + tap selects without erasing. White follows playback. Shift + K8 sets tempo.",
        heading: "Step " + number(selected) + (current ? " · " + pitchName(current.pitch) : " · empty"),
        info: [info("Next pitch", pitchName(pitches[t])), info("Velocity", current?.velocity ?? "—"),
          info("Gate", current ? current.gate + "%" : "—"), info("Chance", current ? current.chance + "%" : "—"),
          info("Swing", lane.swing + "%"), info("Transpose", lane.transpose),
          info("Written", current?.count ?? 0), info("Recorded", lane.takes[selected])] };
    }};
  }

  // An alternative to the pitch keyboard. Swap into the same slot even
  // during playback. No copying, serializing or rebuilding the sequence.
  function lanes() {
    let first = 0, half = 0;
    return { title: "Lanes", draw(ctx) {
      const { state: s } = ctx;
      // Eight steps across, independent of the four-track bank.
      if (s.playing) half = s.step >= 8 ? 8 : 0;
      const pads = list(32, i => {
        const t = first+Math.floor(i/8), j = half+i%8, lane = s.tracks[t];
        const note = lane.steps[j], taken = lane.takes[j], playing = s.playing && lane.step === j;
        return pad(lane.name + "\n" + number(j), noteLabel(lane, j, note, taken),
          playing ? white : taken ? amber : colors[t], playing || taken || note ? full : dim, () => {
            ctx.focus(t);
            ctx.send(command(t, lane, j, note, { pitch: note ? -1 : lane.defaultPitch ?? starter[t] }), lane.name + " · " + number(j));
          });
      });
      for (const n of [0,4]) pads.push(pad(n ? "T5–8" : "T1–4", "Track bank", blue,
        first === n ? full : medium, () => { first = n; }));
      for (const n of [0,8]) pads.push(pad(n ? "9–16" : "1–8", "Step bank", lilac,
        half === n ? full : medium, () => { half = n; }));
      for (let t = first; t < first+4; t++) {
        const lane = s.tracks[t];
        pads.push(pad(lane.name + "\nMute", "Mute " + lane.name, red, lane.mute ? full : dim,
          () => mix(ctx, t, { mute: !lane.mute })));
      }
      const knobs = faders(ctx).slice(0,7);
      knobs.push(ctx.shift ? tempo(ctx) : faders(ctx)[7]);
      return { pads, tracks: trackButtons(ctx), knobs, lead: "Four lanes", sub: half ? "9–16" : "1–8",
        help: "Tap across four tracks at once. Each row owns eight steps. Playback follows time. Use the bottom row to change tracks or browse beats when stopped.",
        hint: "The last four bottom pads mute visible lanes. Switch back to Steps to tune a note. K8 sets Main. Shift + K8 sets tempo.",
        heading: "Notes per pattern", info: s.tracks.map(t => info(t.name, t.slots[t.slot])) };
    }};
  }
  const mixer = () => consolePage(false), sends = () => consolePage(true);
  globalThis.ApcPages = Object.freeze({ patch, steps, patterns, mixer, sends, lanes,
    defaults: Object.freeze([patch, steps, patterns, mixer, sends]) });
})();
