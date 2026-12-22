// Demo adapter. Only this file knows the WASM ABI. The rig can supply its
// own read and dispatch instead of importing this or building stock.js.
(function () {
  "use strict";
  // Keys can reach Bass, Pluck, Reed, Pad and Kit directly or via Thru.
  const colours = [41, 13, 21, 53, 5];
  globalThis.surfaceKeyLights = routes => {
    const lights = new Uint8Array(73);
    const live = state => state === 1 || state === 2;
    const thru = live(routes[0][6]);
    colours.forEach((colour, i) => {
      if (live(routes[0][i]) || (thru && live(routes[9][i]))) lights[i] = colour;
    });
    return lights;
  };
  globalThis.createSurfaceSession = async function (factory = createSurfaceEngine) {
    const m = await factory();
    m._init();
    const list = (n, fn) => Array.from({ length: n }, (_, i) => fn(i));
    const name = i => m.UTF8ToString(m._portName(i));
    const inputs = Object.freeze(list(10, name));
    const outputs = Object.freeze(list(8, i => name(i+10)));
    const channels = [...outputs.slice(0, 5), "Echo", "Room", "Main"];
    function read() {
      let at = m._snapshot() / 4;
      const next = () => m.HEAP32[at++];
      const state = {
        playing: !!next(), recorder: next(), bpm: next(), step: next(), bar: next(),
        panic: !!next(), online: !!next(), dropped: next(), inputs, outputs, sent: []
      };
      state.routes = inputs.map(() => {
        state.sent.push(next());
        return list(8, next);
      });
      state.delivered = list(8, next);
      state.strips = channels.map((name, i) => ({
        name, level: next(), pan: next(), mute: !!next(), routes: next(), peak: next(),
        available: [15, 15, 15, 15, 15, 11, 3, 0][i]
      }));
      state.tracks = list(8, t => {
        const track = { name: inputs[t+1], slot: next(), pending: next(), step: next(),
          mute: !!next(), swing: next(), transpose: next(), slots: list(8, next), takes: [] };
        track.steps = list(16, () => {
          track.takes.push(next());
          const note = { id: next(), pitch: next(), velocity: next(), gate: next(),
            chance: next(), count: next() };
          return note.id ? note : null;
        });
        return track;
      });
      return state;
    }
    const commands = ["stop", "play", "record", "undo", "panic", "resume"];
    function dispatch(a) {
      switch (a.type) {
        case "midi": return !!m._keys(...a.bytes);
        case "route": return !!m._route(a.row, a.col, +a.on);
        case "online": return !!m._online(+a.on);
        case "strip": return !!m._changeStrip(a.index, a.level, a.pan, +a.mute, a.routes);
        case "transport": return !!m._transport(commands.indexOf(a.op), a.track ?? 0);
        case "tempo": return !!m._tempo(a.bpm);
        case "launch": return !!m._launch(a.track, a.slot);
        case "mix": return !!m._trackMix(a.track, +a.mute, a.swing, a.transpose);
        case "step": return !!m._writeStep(a.track, a.slot, a.step, a.id, a.pitch, a.velocity, a.gate, a.chance);
        default: return false;
      }
    }
    // Borrowed stereo buffers at 48 kHz, valid until the next render().
    function render(blocks) {
      if (!Number.isInteger(blocks) || blocks < 1 || blocks > 32) throw RangeError("1–32 blocks");
      const address = m._render(blocks) / 4;
      return [address, address + 2048].map(i => m.HEAPF32.subarray(i, i + blocks * 64));
    }
    // Files is an optional surface. The normal host API stays usable without it.
    const files = globalThis.createFilesPage?.(m, read);
    return { read, dispatch, render, files };
  };
})();
