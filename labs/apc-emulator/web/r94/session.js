"use strict";
// One isolated WASM instance, shared by all three clients. No audio or MIDI I/O.
async function openReed(bytes) {
  const { instance } = await WebAssembly.instantiate(bytes, {});
  const unit = instance.exports;
  unit._initialize();
  const fields =
    "rev drive tone level frame active gates owners71 attacks releases steals starved missing dropped clipped conflicts stale retired duplicates peakVoices".split(
      " ",
    );
  const local =
    "rev drive tone level session seq online page focus sustain held latched commands paused b4 chooser buttons delayedRev delayedSession candidate".split(
      " ",
    );
  function words() {
    return Array.from(new Uint32Array(unit.memory.buffer, unit.readback(), 80));
  }
  function state() {
    const data = words();
    const row = (keys, start) => Object.fromEntries(keys.map((k, i) => [k, data[start + i]]));
    return { ...row(fields, 0), peers: [20, 40, 60].map((i) => row(local, i)) };
  }
  function envelope(source, op, a = 0, b = 0, c = 0, observed) {
    const p = state().peers[source];
    return [source, p.session, p.seq + 1, op, a, b, c, observed ?? p.rev];
  }
  function send(...input) {
    return unit.perform(...envelope(...input));
  }
  function render(blocks) {
    const pcm = new Int16Array(blocks * 128);
    for (let i = 0; i < blocks; ++i) {
      const ptr = unit.renderReed();
      if (!ptr) throw new Error("Sample cache refused the Reed block");
      pcm.set(new Int16Array(unit.memory.buffer, ptr, 128), i * 128);
    }
    return pcm;
  }
  function reset() {
    if (!unit.startReed()) throw new Error("Reed catalog or sample failed validation");
  }
  reset();
  return { state, words, envelope, send, raw: unit.perform, led: unit.led, render, reset };
}
if (typeof module !== "undefined") module.exports = openReed;
