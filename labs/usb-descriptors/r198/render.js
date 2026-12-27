function decode(s) {
  return Uint8Array.from(atob(s), (x) => x.charCodeAt(0));
}
function wasm(s) {
  const x = new WebAssembly.Instance(new WebAssembly.Module(decode(s))).exports;
  x._initialize();
  return x;
}
function wave(b) {
  const v = new DataView(b.buffer, b.byteOffset, b.length),
    tag = (i) => v.getUint32(i);
  requireFit(tag(0) === 0x52494646 && tag(8) === 0x57415645, "Not WAV");
  let ok = false;
  for (let i = 12; i + 8 <= b.length;) {
    const n = v.getUint32(i + 4, true);
    requireFit(i + 8 + n <= b.length, "Short WAV");
    if (tag(i) === 0x666d7420 && n >= 16)
      ok =
        v.getUint16(i + 8, true) === 1 &&
        v.getUint16(i + 10, true) === 1 &&
        v.getUint32(i + 12, true) === 48000 &&
        v.getUint16(i + 22, true) === 16;
    if (tag(i) === 0x64617461 && ok && !(n % 2))
      return new Int16Array(b.buffer, b.byteOffset + i + 8, n / 2);
    i += 8 + n + (n % 2);
  }
  throw Error("Expected mono PCM16 48 kHz");
}
function scenes(song, bytes) {
  if (!bytes)
    return [{ name: "Studio", chains: song.tracks.map((t) => t.chain) }];
  const rows = [];
  for (let i = bytes[704]; i <= Math.min(15, bytes[705]); i++) {
    if (song.scenes[i])
      rows.push({ name: "Scene " + (i + 1), chains: song.scenes[i] });
  }
  if (!rows.length)
    rows.push({
      name: "Saved chains",
      chains: song.tracks.map((t) => t.chain),
    });
  return rows;
}
function synth(dest, events, patch, level, stats) {
  if (!events.length) return;
  new Uint8Array(voice.memory.buffer, voice.input(), 340).set(patch);
  if (!voice.play(4, 0, 0)) {
    stats.rejected++;
    return;
  }
  const ptr = new Int16Array(voice.memory.buffer);
  let i = 0,
    peak = 0;
  for (let j = 0; j < dest.length; j += 32) {
    while (i < events.length && events[i][0] < j + 32) {
      const [, st, k, v] = events[i++];
      voice.note(k, st === 144 ? v : 0);
    }
    const pos = voice.next() / 2;
    for (let n = 0; n < 32 && n + j < dest.length; n++) {
      const x = (ptr[pos + n] * level) / 32768;
      dest[j + n] += x;
      peak = Math.max(peak, Math.abs(x));
    }
  }
  if (!peak) stats.silentSynth++;
}
function renderScene(project, scene) {
  const { song, bytes, bank } = project;
  const stats = {
    hits: 0,
    waves: 0,
    cuts: 0,
    missing: 0,
    midi: 0,
    rejected: 0,
    silentSynth: 0,
    conflicts: 0,
  };
  const plans = scene.chains.map((chain, i) =>
    schedule(clock, song, i, chain, i + 1),
  );
  const duration =
      project.solo != null
        ? plans[project.solo].frames
        : Math.max(...plans.map((p) => p.frames)),
    pcm = new Float32Array(duration);
  const marks = [];
  for (let t = 0; t < 8; t++) {
    if (project.solo != null && project.solo !== t) continue;
    const plan = plans[t],
      notes = [],
      rh = song.rhythm,
      drum = rh || (t >= 2 && t < 6);
    // Defer this track's last sample until its exclusive end is known.
    // Keep it across pattern and loop boundaries, never across tracks.
    let pending;
    function finishSample(until) {
      if (!pending) return;
      const { at, w, speed, gain } = pending;
      pending = null;
      const length = Math.floor(w.length / speed);
      const end = Math.min(until - at, length);
      if (until < duration && end < length) stats.cuts++;
      for (let n = 0; n < end; n++) {
        const x = n * speed,
          a = Math.floor(x);
        pcm[at + n] += gain * (w[a] + ((w[a + 1] ?? 0) - w[a]) * (x - a));
      }
    }
    let p = 0,
      j = 0;
    for (let base = 0; base < duration; base += plan.frames) {
      for (const [f, st, k, v] of plan.events) {
        const at = base + f;
        if (at >= duration) break;
        if (st === 176 && k === 118) p = v >> 4;
        if (st === 176 && k === 119) {
          j = v;
          marks.push([at, t, p, j]);
        }
        if (st !== 144 && st !== 128) continue;
        if (!bytes || (!drum && t < 2)) {
          notes.push([at, st, k, v]);
          if (st === 144) stats.hits++;
          continue;
        }
        if (st !== 144) continue;
        if (!drum) {
          stats.midi++;
          continue;
        }
        stats.hits++;
        finishSample(at);
        const step = song.tracks[t].patterns[p].steps[j],
          flip = step.notes[0]?.sample;
        const def = bytes[rh ? 167190 + t * 41 : 0x26fbc + (t - 2) * 11];
        if (rh && flip === 255 && bytes[167148 + t] !== def) stats.conflicts++;
        const id = flip === 255 ? def : flip;
        const w = bank.get(id);
        if (!w) {
          stats.missing++;
          continue;
        }
        stats.waves++;
        const speed = rh ? 2 ** (Math.max(-36, Math.min(36, k - 72)) / 12) : 1;
        pending = { at, w, speed, gain: v / 127 / 32768 };
      }
    }
    finishSample(duration);
    if (notes.length)
      synth(
        pcm,
        notes,
        bytes
          ? bytes.subarray(0x26d14 + t * 340, 0x26d14 + (t + 1) * 340)
          : copper,
        1,
        stats,
      );
  }
  let peak = 0,
    first = -1;
  for (let i = 0; i < pcm.length; i++) {
    const x = (pcm[i] = Math.tanh(pcm[i] * 0.55) * 0.76);
    if (x && first < 0) first = i;
    peak = Math.max(peak, Math.abs(x));
  }
  return { pcm, stats, peak, first, marks: marks.sort((a, b) => a[0] - b[0]) };
}
