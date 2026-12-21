// A paired mk2 has distinct, explicitly bound panel and piano port IDs.
// One controller instance owns the held edges. UI shortcuts use the same input.
(() => {
  "use strict";
  const { title, two, modes, banks, list, knob, clamp } = MapViews;
  const position = (n) => (4 - (n >> 3)) * 8 + (n % 8);
  const command = [
    "tick",
    "musical",
    "pedal",
    "shift",
    "select",
    "down",
    "up",
    "abort",
    "back",
    "next",
    "strategy",
    "probes",
    "reset",
  ];
  const defaults = { keybed: 0, panel: 1, feedback: 1, guest: 2 };
  globalThis.createMapDesk = async function ({
    factory = createSurfaceEngine,
    ports = defaults,
    now = () => performance.now(),
    feedback = () => {},
    action = () => {},
    change = () => {},
    audit,
  } = {}) {
    if (
      new Set([ports.keybed, ports.panel, ports.guest]).size !== 3 ||
      [ports.keybed, ports.panel, ports.guest, ports.feedback].some((p) => p == null)
    )
      throw Error("Bind three distinct inputs and one output");
    const m = await factory();
    const session = await createSurfaceSession(async () => m);
    const files = session.files,
      paint = MapViews.build(files);
    const field = m._mapValue,
      detail = m._deskState;
    const held = new Map(),
      piano = [new Map(), new Map()],
      leds = new Map();
    const ui = {
      mode: 4,
      bank: 3,
      track: 0,
      armed: -1,
      first: false,
      kit: 0,
      message: "Ready · Drums",
      pedal: false,
      guestPedal: false,
      panel: true,
      keybed: true,
      guest: true,
    };
    let frame,
      last = 0;
    const time = () => (last = Math.max(last, Math.floor(now())));
    const say = (message) => {
      ui.message = message;
    };
    function sync() {
      [
        ui.page,
        ui.previous,
        ui.selecting,
        ui.candidate,
        ui.cross,
        ui.shift,
        ui.shiftDown,
        ui.pedalState,
        ui.count,
        ui.grace,
      ] = list(10, field);
    }
    function read() {
      const s = session.read();
      s.paused = !!detail(0, 0);
      s.tracks.forEach((t, i) => {
        t.enabled = !!detail(1, i);
        t.solo = !!detail(2, i);
      });
      s.tones = list(4, (i) => detail(3, i));
      s.fx = list(2, (i) => detail(4, i));
      s.held = list(2, (i) => detail(5, i));
      s.pedals = list(2, (i) => !!detail(6, i));
      return s;
    }
    function send(a, message) {
      let ok;
      switch (a.type) {
        case "midi":
          ok = m._deskMidi(+(a.portId === ports.guest), ...a.bytes);
          break;
        case "route":
          ok = m._deskRoute(a.row, a.col, +a.on, +ui.pedal);
          break;
        case "hit":
          ok = m._deskHit(a.kit, a.voice, a.velocity);
          break;
        case "pause":
          ok = m._deskControl(0, 0, 0);
          break;
        case "clipStop":
          ok = m._deskControl(1, a.index, 0);
          break;
        case "solo":
          ok = m._deskControl(2, a.index, +a.value);
          break;
        case "tone":
          ok = m._deskControl(3, a.index, a.value);
          break;
        case "effect":
          ok = m._deskControl(4, a.index, a.value);
          break;
        default:
          ok = session.dispatch(a);
      }
      action({ ...a, atMs: last, ok: !!ok });
      if (!ok) say("Unavailable · " + (message || a.type));
      else if (message) say(message);
      return !!ok;
    }
    function midi(guest, bytes) {
      return send({ type: "midi", portId: guest ? ports.guest : ports.keybed, bytes });
    }
    function pedal(guest, on) {
      const field = guest ? "guestPedal" : "pedal";
      if (ui[field] !== on && midi(guest, [176, 64, on ? 127 : 0])) ui[field] = on;
    }
    function releaseButton(n, cancelled = false) {
      if (!held.has(n)) return;
      const up = held.get(n);
      if (cancelled) held.set(n, null);
      else held.delete(n);
      if (up) up(cancelled);
    }
    function interrupt() {
      for (const [n, up] of held) if (up) releaseButton(n, true);
    }
    function gesture(op, value = 0) {
      const code = command.indexOf(op),
        t = time();
      const flags = m._choose(code, value, t);
      if (audit) audit(code, value, t, flags, list(10, field));
      sync();
      if (flags & 1) pedal(0, true);
      if (flags & 2) pedal(0, false);
      if (flags & 32 && !ui.selecting) {
        ui.mode = 4;
        say("Select a track");
      }
      if (flags & 128) say("Sustain is playing · release it before the chord");
      if (flags & 64) say("Empty pad · choose a lit pad");
      if (flags & (4 | 8 | 16)) {
        interrupt();
        if (flags & 16) {
          files.close();
          if (ui.page === 7) files.toggle();
          ui.bank = 3;
        }
        say(
          flags & 4
            ? "Pages · release a pad to choose"
            : flags & 8
              ? "Stayed on " + title(ui.page)
              : "Page · " + title(ui.page)
        );
      }
      return flags;
    }
    function focus(t) {
      ui.track = t;
    }
    function compose() {
      const s = read();
      function strip(index, change) {
        const { level, pan, mute, routes, name } = s.strips[index];
        const [key, v] = Object.entries(change)[0];
        return send(
          { type: "strip", index, level, pan, mute, routes, ...change },
          name + " · " + key + " " + Number(v)
        );
      }
      function level(index, pan = false) {
        const ch = s.strips[index],
          key = pan && index !== 7 ? "pan" : "level";
        return knob(ch.name, ch[key], (d) => strip(index, { [key]: clamp(ch[key] + d) }));
      }
      function strike(i) {
        const hit = m._mapHit(i);
        return { voice: hit >> 7, velocity: hit % 128 };
      }
      const context = {
        state: s,
        ui,
        send,
        strip,
        level,
        say,
        focus,
        strike,
        track: ui.track,
        shift: !!ui.shift,
      };
      const v = paint(context);
      const knobs = list(8, (i) => {
        if (i === 7) return level(7);
        if (ui.selecting) return null;
        if (v.files && i === 0) return v.knobs[0];
        if (ui.bank === 0 || ui.bank === 1) return level(i, ui.bank === 1);
        if (ui.bank === 2) {
          if (i >= 5) return level(i);
          const ch = s.strips[i];
          return knob(ch.name + " sends", ch.routes >> 2, (d) =>
            strip(i, { routes: (ch.routes & 3) | (clamp((ch.routes >> 2) + d, 3) << 2) })
          );
        }
        return v.knobs?.[i] || null;
      });
      const tracks = s.tracks.map((t, i) => {
        if (ui.selecting) return false;
        if (v.files) return v.files.confirm === 64 + i;
        if (ui.shift) return i >= 4 && i - 4 === ui.bank;
        return [
          t.enabled,
          t.solo,
          t.mute,
          (s.recorder >= 0 ? s.recorder : ui.armed) === i,
          ui.track === i,
        ][ui.mode];
      });
      return { ...v, baseTracks: v.tracks, tracks, knobs, state: s, ui: { ...ui }, name: title(ui.page) };
    }
    function refresh(force = false) {
      const v = (frame = compose());
      function light(n, value, status = 144) {
        const code = status * 128 + value;
        if (force || leds.get(n) !== code) {
          leds.set(n, code);
          feedback(ports.feedback, [status, n, value]);
        }
      }
      v.pads.forEach((p, i) => light(position(i), p?.color ?? 0, p?.mode ?? 150));
      v.tracks.forEach((on, i) => light(64 + i, +on));
      modes.forEach((_, i) => light(82 + i, Number(!ui.selecting && ui.mode === i)));
      light(91, v.state.panic ? 2 : +v.state.playing);
      light(93, v.state.recorder >= 0 ? 1 : ui.armed >= 0 ? 2 : 0);
      change(v);
      return v;
    }
    function startRecording() {
      const track = ui.armed;
      if (track < 0 || !detail(1, track) || session.read().routes[0][5] !== 1) {
        say("Enable track and Keys → Record");
        return false;
      }
      if (!send({ type: "transport", op: "record", track }, "Recording · T" + (track + 1))) return false;
      ui.armed = -1;
      return true;
    }
    function arm(track) {
      if (session.read().recorder >= 0) {
        say("Finish the take with Record");
        return;
      }
      ui.armed = ui.armed === track ? -1 : track;
      if (ui.armed >= 0) focus(track);
      say(
        ui.armed < 0
          ? "Disarmed"
          : "T" + (track + 1) + " armed · " + (ui.first ? "first APC note" : "Play")
      );
    }
    function transport(n) {
      const s = session.read(),
        shift = ui.shiftDown;
      if (n === 81 && shift) {
        releaseAll();
        send({ type: "transport", op: "panic" }, "Panic · Shift + Play resumes");
      } else if (s.panic) {
        if (n === 91 && shift) send({ type: "transport", op: "resume" }, "Resumed · stopped");
      } else if (n === 81) {
        ui.armed = -1;
        if (ui.selecting) gesture("back");
        send({ type: "transport", op: "stop" }, "Stopped · rewound");
      } else if (n === 91) {
        if (s.playing) send({ type: "pause" }, "Paused");
        else if (ui.armed >= 0) startRecording();
        else send({ type: "transport", op: "play" }, "Playing");
      } else if (s.recorder >= 0) {
        send({ type: "transport", op: "record", track: s.recorder }, "Take finished");
      } else if (s.playing) {
        if (ui.armed < 0) ui.armed = ui.track;
        startRecording();
      } else if (shift) {
        ui.first = !ui.first;
        say("Record starts · " + (ui.first ? "first APC note" : "Play"));
      } else arm(ui.armed >= 0 ? ui.armed : ui.track);
    }
    function row(i, v) {
      const { state: s } = v;
      if (ui.shift) {
        if (i > 3) {
          ui.bank = i - 4;
          say("Knobs · " + banks[ui.bank]);
        } else if (i === 2) gesture("back");
        else if (i === 3) gesture("next");
        else if (ui.page === 0) v.baseTracks[i].press();
        else if (ui.page === 2) v.pads[32 + i].press();
        else focus((ui.track + (i ? 1 : 7)) % 8);
        return;
      }
      if (v.files) return v.baseTracks[i]?.press?.();
      const t = s.tracks[i];
      switch (ui.mode) {
        case 0:
          send({ type: "clipStop", index: i }, "Clip stopped · " + t.name);
          break;
        case 1:
          send({ type: "solo", index: i, value: !t.solo }, "Solo · " + t.name);
          break;
        case 2:
          send(
            { type: "mix", track: i, mute: !t.mute, swing: t.swing, transpose: t.transpose },
            "Mute · " + t.name
          );
          break;
        case 3:
          arm(i);
          break;
        case 4:
          focus(i);
          say("Selected · " + t.name);
          break;
      }
    }
    function pianoEdge(guest, [status, n, v]) {
      if (status === 176) {
        if (n !== 64) return;
        if (guest) pedal(1, v >= 64);
        else gesture("pedal", +(v >= 64));
        return;
      }
      if (!guest) gesture("musical");
      const map = piano[guest];
      if (status === 144 && v) {
        if (map.has(n)) return;
        if (!guest && compose().capture?.(n, v)) {
          map.set(n, false);
          return;
        }
        if (!guest && ui.first && ui.armed >= 0 && !session.read().playing) startRecording();
        map.set(n, midi(guest, [144, n, v]));
      } else {
        if (map.get(n)) midi(guest, [128, n, 0]);
        map.delete(n);
      }
    }
    function panel([status, n, v]) {
      if (status === 176) {
        if (v && v !== 64) compose().knobs[n - 48]?.turn(v < 64 ? v : v - 128);
        return;
      }
      const down = status === 144 && v !== 0;
      if (down === held.has(n)) return;
      if (down) held.set(n, null);
      if (n === 98 || n === 86) {
        gesture(n === 98 ? "shift" : "select", +down);
        if (!down) held.delete(n);
        return;
      }
      if (!down) {
        releaseButton(n);
        return;
      }
      if (!ui.cross) gesture("musical"); // resolve a held Select before a track
      if (n === 81 || n === 91 || n === 93) {
        transport(n);
        return;
      }
      if (ui.selecting) {
        if (n < 40) {
          gesture("down", n);
          held.set(n, (cancelled) => gesture(cancelled ? "abort" : "up", n));
        } else if (n === 66 && ui.shift) gesture("back");
        return;
      }
      if (n >= 82 && n < 86) {
        ui.mode = n - 82;
        say(modes[ui.mode] + " · choose track 1–8");
        return;
      }
      const view = compose();
      const up =
        n < 40 ? view.pads[position(n)]?.press?.() : n >= 64 && n < 72 ? row(n - 64, view) : null;
      if (typeof up === "function") held.set(n, up);
      if (ui.page === 7 && !files.active()) gesture("back");
    }
    function input(id, bytes) {
      const guest = id === ports.guest;
      if (guest ? !ui.guest : !(ui.panel && ui.keybed) || (id !== ports.keybed && id !== ports.panel))
        return false;
      if (
        bytes?.length !== 3 ||
        ![128, 144, 176].includes(bytes[0]) ||
        ![bytes[1], bytes[2]].every((x) => Number.isInteger(x) && x >= 0 && x < 128)
      )
        return false;
      gesture("tick");
      if (id === ports.panel) panel(bytes);
      else pianoEdge(+guest, bytes);
      refresh();
      return true;
    }
    function clearPiano(index) {
      for (const [n, played] of piano[index]) if (played) midi(index, [128, n, 0]);
      piano[index].clear();
      pedal(index, false);
      m._deskLost(index);
    }
    function releasePair() {
      interrupt();
      held.clear();
      gesture("reset");
      clearPiano(0);
      ui.armed = -1;
      if (ui.page === 7) {
        files.close();
        files.toggle();
      }
    }
    function releaseAll() {
      releasePair();
      clearPiano(1);
      refresh();
    }
    function connect(which, on) {
      if (!["keybed", "panel", "guest"].includes(which)) return;
      if (!on) which === "guest" ? clearPiano(1) : releasePair();
      ui[which] = on;
      say(which + (on ? " connected" : " disconnected"));
      refresh(true);
    }
    function option(name, value) {
      if (name === "strategy" || name === "probes") gesture(name, +value);
      if (name === "first") ui.first = !!value;
      refresh();
    }
    function tick() {
      if (gesture("tick")) refresh();
    }
    sync();
    refresh(true);
    return {
      input,
      session,
      read,
      ports,
      view: () => frame,
      option,
      tick,
      connect,
      releaseAll,
      refresh,
      cancel(n) {
        releaseButton(n, true);
        refresh();
      },
    };
  };
})();
