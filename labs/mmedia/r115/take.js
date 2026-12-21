// MIT · One list of PC Keys messages for the sampler, Alpha model and MIDI.
// Times are whole milliseconds. They are also exact 48-frame boundaries.
import binary from "./alpha.js";

export const factory = { attack: 5, release: 38 };
export const duration = 2000;
const melody = [[62, 65, 69], [69], [65], [72]];
const gate = 64;
export function events({ attack, release }) {
  const commands = [
    [0, 0xb2, 73, attack],
    [0, 0xb2, 72, release],
  ];
  for (const [beat, chord] of melody.entries()) {
    const start = beat * 500;
    for (const key of chord) commands.push([start, 0x92, key, beat ? 104 : 88]);
    for (const key of chord) commands.push([start + gate, 0x82, key, 0]);
  }
  return commands;
}

export function readPatch(text) {
  const state = JSON.parse(text);
  if (
    !state ||
    state.format !== "NIGHT8-REED-1" ||
    Object.keys(state).length !== 3 ||
    ![state.attack, state.release].every(
      (v) => Number.isInteger(v) && v >= 0 && v <= 127,
    )
  )
    throw Error("Invalid patch");
  return { attack: state.attack, release: state.release };
}

export function shape({ attack, release }) {
  return {
    rise: 1 + Math.round((attack * 48) / 127),
    fall: 4 + Math.round((release * 92) / 127),
  };
}

// Play the original 24 kHz R98 Reed at its recorded length. Each key has
// its own pitch, linear attack and release. No loop, synthetic sustain or FX.
export function sampled(reed, state) {
  const { rise, fall } = shape(state),
    pcm = new Int16Array(duration * 48);
  for (const [ms, status, note, vel] of events(state)) {
    if (status !== 0x92) continue;
    const step = 0.5 * 2 ** ((note - reed.root) / 12);
    for (let i = 0; i < (gate + fall) * 48 && i * step < reed.pcm.length; i++) {
      const index = i * step,
        j = Math.floor(index);
      const a = reed.pcm[j],
        b = reed.pcm[j + 1] ?? 0;
      const gain = Math.min(
        1,
        i / (rise * 48),
        1 - (i - gate * 48) / (fall * 48),
      );
      pcm[ms * 48 + i] += Math.trunc(
        ((a + (b - a) * (index - j)) * vel * gain) / (127 * 2),
      );
    }
  }
  return [pcm];
}

let module;
export function simulated(state) {
  module ??= new WebAssembly.Module(
    Uint8Array.from(atob(binary), (c) => c.charCodeAt(0)),
  );
  const a = new WebAssembly.Instance(module).exports;
  a._initialize();
  if (!a.prepare()) throw Error("Alpha model failed to start.");
  const queue = events(state),
    left = new Int16Array(duration * 48),
    right = left.slice();
  let block;
  for (let ms = 0; ms < duration; ms++) {
    while (queue.length && queue[0][0] === ms) {
      const [, status, key, value] = queue.shift();
      if (!a.message(status, key, value)) throw Error("MIDI rejected.");
    }
    const offset = a.tick();
    block ??= new Int16Array(a.memory.buffer, offset, 96);
    for (let i = 0; i < 48; i++) {
      left[ms * 48 + i] = block[i * 2];
      right[ms * 48 + i] = block[i * 2 + 1];
    }
  }
  if (a.dropped() || a.strikes() !== 6) throw Error("Incomplete Alpha render.");
  return [left, right];
}
