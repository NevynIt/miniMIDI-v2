// Optional boundary for the Virtual Rig owner. No imports, worker or globals
// from that application. Host transports structured actions, never raw text.
(() => {
  "use strict";
  const step = 720000; // Sequencer v1 ticks per sixteenth
  const names = ["Kick","Clap","Hats","Rim","Bass","Pluck","Pad","Lead"];
  const defaults = [36,38,42,50,36,60,55,72];

  // Run on the score owner using a full labs/sequencer/src/lab.cpp snapshot.
  // Emit the small normalized view on change. Leave longer patterns intact.
  function scoreView(s) {
    const tracks = s.heads.map((h, i) => ({
      name: names[i], defaultPitch: defaults[i], slot: h[0], pending: h[4],
      step: Math.floor(h[2]/step), mute: !!s.mix[i][5], swing: s.mix[i][2], transpose: s.mix[i][0],
      slots: Array(8).fill(0), steps: Array(16).fill(null), takes: Array(16).fill(0)
    }));
    for (const [id,t,slot,at,gate,status,pitch,velocity,,chance,,,pass] of s.rows) {
      if ((status & 240) !== 144 || !velocity) continue;
      const lane = tracks[t], i = Math.floor(at/step);
      ++lane.slots[slot];
      if (slot !== lane.slot || i < 0 || i >= 16) continue;
      if (pass || !gate) ++lane.takes[i];
      else if (lane.steps[i]) ++lane.steps[i].count;
      else lane.steps[i] = { id, pitch, velocity, gate: Math.round(gate*100/step), chance, count: 1 };
    }
    return { tracks, bpm: Math.round(s.time[2]/1000), recorder: s.time[6], playing: !!s.time[3],
      step: Math.floor(s.time[1]/step)%16, bar: Math.floor(s.time[1]/step/16) };
  }

  // Return argument lists for the existing send(op,...values) on the score
  // owner. Call flush first and read back after. Reject stale or unsafe edits.
  function scoreCommands(s, a) {
    const t = a.track;
    if (a.type === "tempo") return [["tempo",a.bpm*1000]];
    if (a.type === "launch") return [["request", +(t === -1), Math.max(t,0), a.slot, +!!s.time[3]]];
    if (!s.heads[t]) return null;
    const slot = s.heads[t][0];
    if (a.type === "transport") {
      if (a.op === "undo") return [["undo",t,slot]];
      if (a.op === "record") {
        if (s.time[6] >= 0) return [["end"]];
        return s.time[3] ? [["dub",t]] : [["play"],["dub",t]];
      }
      return ["play","stop"].includes(a.op) ? [[a.op]] : null;
    }
    if (a.type === "mix") {
      const m = s.mix[t].slice();
      m[0] = a.transpose;
      m[2] = a.swing;
      m[5] = +a.mute;
      return [["mix",t,...m]];
    }
    if (a.type !== "step" || slot !== a.slot || a.step*step >= s.patterns[t*8+slot][0]) return null;
    const note = scoreView(s).tracks[t].steps[a.step];
    if ((note?.id ?? 0) !== a.id) return null;
    if (a.pitch < 0) return a.id ? [["erase",a.id]] : null;
    const row = s.rows.find(r => r[0] === a.id);
    // Keep microtiming, channel, source, repeats, every and fractional gates.
    const gate = note?.gate === a.gate ? row[4] : Math.round(a.gate * step/100);
    return [[row ? "edit" : "put", a.id || t, slot, row?.[3] ?? a.step*step, gate,
      row?.[5] ?? 144+t, a.pitch, a.velocity, row?.[8] ?? t+1, a.chance, row?.[10] ?? 1, row?.[11] ?? 1]];
  }

  // Run next to the rig's authoritative wiring. The panel and the old
  // pads-to-drums mapping must never receive the same gesture.
  function rigView(rig, score, model, peaks = []) {
    const inputs = model.inputs.map(n => n.replace(/^APC /,""));
    const outputs = [...model.slots.slice(0,5), "Record", "—", "—"];
    const routes = inputs.map((_,r) => [
      ...rig.players.map(p => p ? +!!(p.sources & (1 << r)) : null),
      r === 0 ? +rig.capture : null, null, null
    ]);
    const strips = rig.strips.map((s,i) => ({ ...s, name: model.slots[i],
      available: model.available(i), empty: i < 5 && !rig.players[i], peak: peaks[i] ?? 0 }));
    strips.push({ name:"Main", level:rig.master, pan:64, mute:false, canMute:false, routes:0,
      available:0, peak:Math.max(peaks[7] ?? 0, peaks[8] ?? 0) });
    return { ...score, panic:!!rig.panic, inputs, outputs, routes, strips, buses:model.buses };
  }
  function rigDispatch(rig, a, emit, toScore) {
    if (a.type === "midi") return emit({ type:"apc", input:0, bytes:a.bytes, due:a.time });
    if (a.type === "transport") {
      if (["resume","panic"].includes(a.op)) return emit({ type:a.op });
      if ((rig.panic && a.op !== "stop") || (a.op === "record" && !rig.recording && !rig.capture)) return false;
    }
    if (a.type === "route") {
      if (a.row === 0 && a.col === 5) return rig.capture === a.on || emit({ type:"capture" });
      const p = rig.players[a.col];
      if (!p) return false;
      return !!(p.sources & (1 << a.row)) === a.on || emit({ type:"input", id:p.id, input:a.row });
    }
    if (a.type === "strip") {
      const row = a.index, id = rig.players[row]?.id, prev = rig.strips[row];
      if (row === 7) return !a.mute && emit({ type:"master", value:a.level });
      if (!prev || (row < 5 && !id)) return false;
      const change = (key,value) => emit({ type:"channel", row, id, key, value });
      for (const key of ["level","pan","mute"]) if (a[key] !== prev[key]) change(key,a[key]);
      for (let b = 0; b < 4; ++b) if ((a.routes ^ prev.routes) & (1<<b)) change("routes",b);
      return true;
    }
    return toScore(a);
  }
  globalThis.ApcBridge = Object.freeze({ scoreView, scoreCommands, rigView, rigDispatch });
})();
