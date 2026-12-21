// APC Key 25 mk2 surface host. No DOM, Web MIDI, application or audio imports.
(() => {
  "use strict";
  const padIndex = n => (4 - Math.floor(n / 8)) * 8 + n % 8; // its own inverse
  function create({ pages, read, dispatch, feedback, files, ports = { keybed: 0, panel: 1, feedback: 1 },
                    change = () => {}, now = () => performance.now() }) {
    if (ports.keybed === ports.panel || !pages.length || pages.length > 5)
      throw Error("Use distinct inputs and one to five page factories");
    const variants = pages.map(factory => Array.isArray(factory) ? factory.slice() : [factory]);
    const slots = variants.map(choices => choices[0]());
    const held = new Map(), keys = new Map(), leds = new Map();
    let index = 0, track = 0, shift = false, sustain = false, closed = false, view;
    let message = "", rejected = false, flashUntil = 0, failedPad = -1, touching = -1;

    function send(action, label) {
      const ok = dispatch(action) !== false;
      if (label || !ok) {
        message = label || action.type;
        rejected = !ok;
        failedPad = ok ? -1 : touching;
        flashUntil = now() + 850;
      }
      return ok;
    }
    function draw() {
      const state = read();
      const owner = files?.active() ? files : slots[index];
      const page = owner.draw({
        state, track, shift, send,
        focus: t => { if (state.tracks[t]) track = t; }
      });
      return { pads: [], tracks: [], knobs: [], ...page, index, state, track, shift,
        titles: slots.map(s => s.title), message, rejected };
    }
    function light(force, note, value, status = 0x90) {
      const code = status * 128 + value;
      if (force || leds.get(note) !== code) {
        feedback(ports.feedback, [status, note, value]);
        leds.set(note, code);
      }
    }
    function refresh(force = false) {
      if (closed) return;
      view = draw();
      const flash = !view.files && now() < flashUntil;
      for (let n = 0; n < 40; ++n) {
        const p = view.pads[padIndex(n)];
        if (flash && failedPad === n) light(force, n, 5, 0x9d);
        else light(force, n, p?.color ?? 0, p?.mode ?? 0x96);
      }
      for (let i = 0; i < 8; i++) light(force, 64+i, Number(view.tracks[i]?.lit ?? 0));
      for (let i = 0; i < 5; i++) light(force, 82+i, +(i === index));
      light(force, 91, view.state.panic ? 2 : +view.state.playing);
      light(force, 93, +(view.state.recorder >= 0));
      change(view);
      return view;
    }
    function cancelPad(n) {
      if (!held.has(n)) return;
      held.get(n)?.(true);
      held.set(n, null); // require a new down edge on the incoming page
    }
    function cancelPads() {
      for (const n of held.keys()) cancelPad(n);
    }
    function toggleFiles() {
      if (closed || !files) return;
      cancelPads();
      files.toggle();
      message = "";
      rejected = false;
      failedPad = -1;
      return refresh();
    }
    function leaveFiles() {
      if (!files?.active()) return;
      cancelPads();
      files.close();
    }
    function select(i, cycle = false) {
      if (closed || !slots[i]) return;
      leaveFiles();
      if (cycle && variants[i].length > 1) {
        cancelPads();
        variants[i].push(variants[i].shift());
        slots[i] = variants[i][0]();
      }
      if (index !== i) {
        cancelPads();
        index = i;
        message = "";
        rejected = false;
        failedPad = -1;
      }
      return refresh();
    }
    function replace(i, factory) {
      if (closed || !slots[i]) return;
      leaveFiles();
      const next = factory();
      if (i === index) cancelPads();
      variants[i] = [factory];
      slots[i] = next;
      message = "";
      rejected = false;
      failedPad = -1;
      return refresh();
    }
    function transport(op) {
      if (closed) return;
      if (op === "panic") release();
      send({ type: "transport", op, track }, op === "record" ? "Overdub · " + read().tracks[track].name : op);
      refresh();
    }
    function keyboard(bytes, time) {
      const [status, pitch, velocity] = bytes;
      const play = () => send({ type: "midi", portId: ports.keybed, bytes: [...bytes], time });
      if (status === 0xb0) {
        if (pitch === 64) sustain = velocity >= 64;
        play();
      } else if (status === 0x90 && velocity) {
        if (keys.has(pitch)) return;
        // A step can take ownership of an entire note, including the release.
        const captured = !!draw().capture?.(pitch, velocity);
        keys.set(pitch, !captured && play());
      } else {
        if (keys.get(pitch)) play();
        keys.delete(pitch);
      }
    }
    function panel([status, n, v]) {
      if (status === 0xb0) {
        if (v && v !== 64) draw().knobs[n-48]?.turn?.(v < 64 ? v : v-128);
        return;
      }
      if (status === 0x80 || !v) {
        if (n === 98) shift = false;
        held.get(n)?.(false);
        held.delete(n);
        return;
      }
      if (held.has(n)) return;
      held.set(n, null);
      if (n === 98) shift = true;
      // Only panel presses get this far. A keybed B4 has the same note
      // number as Track 8. Never fall through to Patterns' All 8.
      else if (files?.shortcut(shift, n)) toggleFiles();
      else if (n >= 82 && n <= 86) select(n - 82, shift);
      else if (n === 91) transport(shift ? "resume" : read().playing ? "stop" : "play");
      else if (n === 81) transport(shift ? "panic" : "stop");
      else if (n === 93) transport(shift ? "undo" : "record");
      else {
        const page = draw();
        const button = n < 40 ? page.pads[padIndex(n)] : page.tracks[n - 64];
        const up = button?.press?.();
        if (typeof up === "function") held.set(n, up);
      }
    }
    function input(portId, bytes, time) {
      if (closed || (portId !== ports.keybed && portId !== ports.panel) ||
          bytes?.length !== 3 || ![0x80, 0x90, 0xb0].includes(bytes[0]) ||
          ![bytes[1], bytes[2]].every(x => Number.isInteger(x) && x >= 0 && x <= 127)) return false;
      touching = portId === ports.panel && bytes[0] !== 0xb0 ? bytes[1] : -1;
      if (portId === ports.keybed) keyboard(bytes, time);
      else panel(bytes);
      touching = -1;
      refresh();
      return true;
    }
    function release(closeFiles = true) {
      if (closed) return;
      cancelPads();
      if (closeFiles) files?.close();
      held.clear();
      shift = false;
      for (const [pitch, played] of keys)
        if (played) send({ type: "midi", portId: ports.keybed, bytes: [0x80, pitch, 0] });
      if (sustain) send({ type: "midi", portId: ports.keybed, bytes: [0xb0, 64, 0] });
      keys.clear();
      sustain = false;
      refresh();
    }
    function rebind(next) {
      if (closed || next.keybed === next.panel) return false;
      release();
      for (const n of leds.keys()) light(true, n, 0);
      ports = { ...next };
      refresh(true);
      return true;
    }
    function dispose() {
      if (closed) return;
      release();
      closed = true;
      for (const n of leds.keys()) light(true, n, 0);
    }
    refresh(true);
    return { input, refresh, select, replace, toggleFiles, transport, cancelPad, release, rebind, dispose, view: () => view };
  }
  globalThis.ApcSurface = Object.freeze({ create });
})();
