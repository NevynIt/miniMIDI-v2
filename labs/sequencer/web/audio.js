// A deliberately separate monitor. The only score it sees is the ordered output port.
class Monitor {
  constructor(ctx, destination = ctx.destination) {
    this.ctx = ctx;
    this.enabled = true;
    this.voices = new Map();
    this.hold = new Set();
    this.released = [];
    const gain = (v) => {
      let g = ctx.createGain();
      g.gain.value = v;
      return g;
    };
    const comp = ctx.createDynamicsCompressor();
    comp.threshold.value = -16;
    comp.knee.value = 12;
    comp.ratio.value = 5;
    comp.attack.value = 0.003;
    comp.release.value = 0.17;
    this.master = gain(0.73);
    this.meter = ctx.createAnalyser();
    this.meter.fftSize = 1024;
    comp.connect(this.master).connect(this.meter).connect(destination);
    let seed = 127;
    const noise = () => {
      seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
      return seed / 2147483648 - 1;
    };
    this.hiss = ctx.createBuffer(1, ctx.sampleRate, ctx.sampleRate);
    let h = this.hiss.getChannelData(0);
    for (let i = 0; i < h.length; i++) h[i] = noise();
    const space = ctx.createConvolver(),
      ir = ctx.createBuffer(2, Math.floor(ctx.sampleRate * 1.35), ctx.sampleRate);
    for (let j = 0; j < 2; j++) {
      let a = ir.getChannelData(j);
      for (let i = 0; i < a.length; i++) a[i] = noise() * Math.pow(1 - i / a.length, 3.8);
    }
    space.buffer = ir;
    space.connect(comp);
    this.strips = Array.from({ length: 8 }, (_, tr) => {
      const level = gain(1),
        filter = ctx.createBiquadFilter(),
        pan = ctx.createStereoPanner();
      filter.type = 'lowpass';
      filter.frequency.value = 18000;
      filter.Q.value = 0.28;
      pan.pan.value = [0, -0.045, 0.22, -0.34, 0, 0.18, -0.18, 0.27][tr];
      filter.connect(level).connect(pan).connect(comp);
      pan.connect(gain([0, 0.17, 0.075, 0.27, 0.005, 0.28, 0.34, 0.31][tr])).connect(space);
      return { filter, level, pan };
    });
  }
  off(v, t) {
    if (v.end) return;
    v.end = true;
    const start = Math.max(t, v.start + 0.011);
    v.g.gain.setTargetAtTime(0.00001, start, v.tail);
    v.parts.forEach((o) => o.stop(start + v.tail * 8 + 0.01));
  }
  kill() {
    for (const a of this.voices.values()) for (const v of a) this.off(v, this.ctx.currentTime);
    for (const v of this.released) this.off(v, this.ctx.currentTime);
    this.hold.clear();
    this.voices.clear();
    this.released = [];
  }
  send(row, time, pedal = row[2]) {
    const [, , tr, port, status, key, vel, source] = row;
    const ctx = this.ctx,
      t = Math.max(time, ctx.currentTime),
      kind = status & 240,
      strip = this.strips[tr];
    if (!strip || port === 5) return;
    if (kind === 176) {
      if (key === 74) strip.filter.frequency.setTargetAtTime(190 * Math.pow(94, vel / 127), t, 0.009);
      if (key === 7 || key === 11) strip.level.gain.setTargetAtTime(vel / 127, t, 0.012);
      if (key === 64) {
        if (vel >= 64) this.hold.add(pedal);
        else {
          this.hold.delete(pedal);
          this.released = this.released.filter((v) => {
            if (v.pedal === pedal) this.off(v, t);
            return v.pedal !== pedal;
          });
        }
      }
      if (key === 123 || key === 120) this.kill();
      return;
    }
    const id = [tr, port, status & 15, key, source].join('/');
    let voices = this.voices.get(id) || [];
    if (kind === 128 || (kind === 144 && !vel)) {
      let v = voices.shift();
      if (v) {
        if (this.hold.has(pedal)) this.released.push(v);
        else this.off(v, t);
      }
      if (!voices.length) this.voices.delete(id);
      return;
    }
    if (kind !== 144 || !this.enabled) return;
    const volume = vel / 127;
    const freq = 440 * Math.pow(2, (key - 69) / 12);
    const gain = (to, v) => {
      let n = ctx.createGain();
      n.gain.value = v;
      n.connect(to);
      return n;
    };
    const filter = (to, type, hz, q = 0.6) => {
      let n = ctx.createBiquadFilter();
      n.type = type;
      n.frequency.value = hz;
      n.Q.value = q;
      n.connect(to);
      return n;
    };
    const osc = (to, type, f, end) => {
      let n = ctx.createOscillator();
      n.type = type;
      n.frequency.value = f;
      n.connect(to);
      n.start(t);
      if (end) n.stop(t + end);
      return n;
    };
    const out = strip.filter;
    function burst(to, v, decay, f, kind = 'highpass', offset = 0) {
      const g = gain(to, 0),
        b = ctx.createBufferSource();
      g.gain.setValueAtTime(v * volume, t + offset);
      g.gain.exponentialRampToValueAtTime(0.0001, t + offset + decay);
      b.buffer = this.hiss;
      b.connect(filter(g, kind, f, 1.05));
      b.start(t + offset, 0.12);
      b.stop(t + offset + decay + 0.02);
    }
    const noise = burst.bind(this);
    if (tr === 0) {
      let g = gain(out, 0);
      g.gain.setValueAtTime(volume * 1.05, t);
      g.gain.exponentialRampToValueAtTime(0.0001, t + 0.52);
      let b = osc(g, 'sine', 180, 0.55);
      b.frequency.exponentialRampToValueAtTime(61, t + 0.026);
      b.frequency.exponentialRampToValueAtTime(42, t + 0.18);
      noise(out, 0.25, 0.016, 3300);
      return;
    }
    if (tr === 1) {
      for (let i = 0; i < 3; i++)
        noise(out, 0.61, i === 2 ? 0.29 : 0.043, 1400 + i * 180, 'bandpass', i * 0.009);
      noise(out, 0.19, 0.16, 5100);
      let g = gain(out, 0);
      g.gain.setValueAtTime(0.25 * volume, t);
      g.gain.exponentialRampToValueAtTime(0.0001, t + 0.115);
      osc(g, 'triangle', 190, 0.13);
      return;
    }
    if (tr === 2) {
      noise(out, 0.34, key === 46 ? 0.46 : 0.098, 7900);
      noise(out, 0.13, 0.072, 5500, 'bandpass');
      return;
    }
    if (tr === 3) {
      noise(out, 0.25, 0.067, 1200, 'bandpass');
      for (let f of [freq * 2.35, freq * 3.48]) {
        let g = gain(out, 0);
        g.gain.setValueAtTime(0.17 * volume, t);
        g.gain.exponentialRampToValueAtTime(0.0001, t + 0.17);
        osc(g, 'sine', f, 0.2);
      }
      return;
    }
    const g = gain(out, 0.00001),
      parts = [];
    const amp = volume * [0, 0, 0, 0, 0.34, 0.24, 0.113, 0.155][tr];
    const attack = tr === 6 ? 0.045 : 0.005;
    g.gain.setValueAtTime(0.00001, t);
    g.gain.linearRampToValueAtTime(amp, t + attack);
    g.gain.setTargetAtTime(tr === 5 ? 0.00001 : amp * 0.62, t + attack, tr === 5 ? 0.09 : 0.21);
    const low = filter(g, 'lowpass', 900, 0.86);
    const color = tr === 4 ? 1550 : tr === 6 ? 2100 : 4200;
    low.frequency.setValueAtTime(color, t);
    low.frequency.exponentialRampToValueAtTime(tr === 4 ? 260 : 880, t + (tr === 6 ? 0.61 : 0.18));
    parts.push(osc(low, tr === 4 ? 'sawtooth' : tr === 6 ? 'sawtooth' : 'triangle', freq));
    parts.push(
      osc(
        gain(low, tr === 4 ? 0.76 : 0.44),
        tr === 6 ? 'triangle' : 'sine',
        freq * (tr === 5 ? 2.004 : 1.005)
      )
    );
    if (tr === 5) parts.push(osc(gain(low, 0.15), 'sine', freq * 3.01));
    if (voices.length >= 4) this.off(voices.shift(), t);
    voices.push({ tr, pedal, g, parts, start: t, tail: tr === 6 ? 0.13 : tr === 4 ? 0.023 : 0.048 });
    this.voices.set(id, voices);
  }
}
function waveBlob(buffer) {
  const n = buffer.length,
    bytes = new ArrayBuffer(44 + n * 4),
    v = new DataView(bytes);
  let i = 0;
  const text = (s) => {
    for (let c of s) v.setUint8(i++, c.charCodeAt(0));
  };
  const num = (x, b = 4) => {
    v[b === 2 ? 'setInt16' : 'setUint32'](i, x, true);
    i += b;
  };
  text('RIFF');
  num(36 + n * 4);
  text('WAVEfmt ');
  num(16);
  num(1, 2);
  num(2, 2);
  num(buffer.sampleRate);
  num(buffer.sampleRate * 4);
  num(4, 2);
  num(16, 2);
  text('data');
  num(n * 4);
  const L = buffer.getChannelData(0),
    R = buffer.getChannelData(1);
  for (let j = 0; j < n; j++) {
    num(Math.max(-1, Math.min(1, L[j])) * 32767, 2);
    num(Math.max(-1, Math.min(1, R[j])) * 32767, 2);
  }
  return new Blob([bytes], { type: 'audio/wav' });
}
