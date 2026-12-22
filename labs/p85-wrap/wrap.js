// Adapted from Jill's P-85 Wrap chart. Commands are assigned from both
// ends so short keyboards keep a playable stretch in the middle.
(typeof window==="undefined"?globalThis:window).PianoWrap = class PianoWrap {
  constructor(profile, emit) {
    this.profile = profile;
    this.emit = emit;
    this.part = 'lower';
    this.held = new Map();
    this.presets = new Map();
    this.latched = this.pedal = this.sustained = this.record = false;
  }

  get active() {
    return this.latched || this.pedal;
  }

  modifier(on) {
    this.latched = !!on;
    this.emit('change');
  }

  reset() {
    for (const id of this.held.keys()) this.release(id);
    if (this.sustained) this.emit('sustain', 0);
    this.pedal = this.sustained = this.record = false;
    this.modifier(false);
  }

  role(n) {
    const {first, count} = this.profile;
    const i = n - first;
    if (i < 0 || i >= count) return '';
    if (i < 3) return ['Lower', 'Store', 'Upper'][i];

    // Reserve 24 musical keys where possible, then expand the preset bank.
    const low = Math.min(27, Math.max(4, count - 34));
    if (i < low) return 'Preset ' + (i - 2);
    if (count === 88) {
      if (i < 51) return '';
      if (i < 55) return ['Output','Channel','Bank low','Bank high'][i-51];
      if (i === 62) return 'Scale';
      if (i < 75 && i >= 63) return 'Value ' + (i-63);
      if (i >= 75) return ['Arp','Arp 1','Arp 2','Arp 3','Arp 4','Drums','Beat 1','Beat 2','Beat 3','Beat 4','Beat 5','Click','Meter'][i-75];
    }
    const start = count === 88 ? 55 : count - 7;
    const j = i - start;
    if (j >= 0 && j < 7) {
      return ['Voice −', 'Voice +', 'Reset pitch', '−12', '+12', '−1', '+1'][j];
    }

    return '';
  }

  voice(index) {
    return ['Kit', 'Bass', 'Reed', 'Pad', 'Lead', 'Bell', 'Pluck', 'Organ'][index];
  }

  command(label) {
    const p = this.profile;
    const hand = this.part;
    const index = hand === 'upper' ? 1 : 0;
    const held = name => Array.from(this.held.values()).includes(name);
    let message = label;
    if (label === 'Upper' || label === 'Lower') {
      this.part = label.toLowerCase();
    } else if (label.startsWith('Preset ')) {
      if (held('Store')) {
        this.presets.set(label, {
          lower: p.lower, upper: p.upper, split: p.split, transpose: p.transpose.slice()
        });
        message += ' saved';
      } else if (this.presets.has(label)) {
        const saved = this.presets.get(label);
        Object.assign(p, saved, {transpose: saved.transpose.slice()});
        message += ' recalled';
      } else message += ' empty';
    } else if (label === 'Store') {
      message = 'Keep holding and tap a preset';

    } else if (label === 'Reset pitch' || /^[−+]/.test(label)) {
      const delta = Number(label.replace('−', '-'));
      p.transpose[index] = delta ? Math.max(-48, Math.min(48, p.transpose[index] + delta)) : 0;
      message = hand + ' pitch ' + p.transpose[index];
    } else {
      if (label.startsWith('Voice')) {
        p[hand] = held('Voice −') && held('Voice +') ? 0
          : (p[hand] + (label === 'Voice +' ? 1 : 7)) % 8;
      } else {
        this.emit('message',label+' · reserved for a later experiment'); return;
      }
      message = hand + ' · ' + this.voice(p[hand]);
    }
    this.emit('change');
    this.emit('message', message);
  }

  release(id) {
    const press = this.held.get(id);
    this.held.delete(id);
    if (Array.isArray(press)) this.emit('note', press[0], press[1], 0);
  }

  input(status, n, v, source = 0) {
    const p = this.profile;
    const kind = status & 240;
    if (kind === 176) {
      const down = v >= 64;
      if (p.pedals >= 2 && n === p.modifier) {
        this.pedal = down;
        this.emit('change');
      } else if (p.pedals >= 1 && n === p.sustain) {
        this.sustained = down;
        this.emit('sustain', down ? 127 : 0);
      } else if (p.pedals >= 3 && n === p.middle) {
        if (p.recordPedal && down && !this.record) this.emit('transport', 93);
        this.record = down;
      }
      return;
    }
    if (kind !== 144 && kind !== 128) return;
    const id = source * 2048 + (status & 15) * 128 + n;
    this.release(id);
    if (kind === 128 || !v || n < p.first || n >= p.first + p.count) return;
    const label = this.active && this.role(n);
    if (label) {
      this.held.set(id, label);
      this.command(label);
    } else {
      const upper = n >= p.split;
      const pitch = n + p.transpose[upper ? 1 : 0];
      if (pitch < 0 || pitch > 127) return;
      const track = upper ? p.upper : p.lower;
      this.held.set(id, [track, pitch]);
      this.emit('note', track, pitch, v);
    }
  }
};
