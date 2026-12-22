// Adapted from Jill's P-85 Wrap chart. Commands are assigned from both
// ends so short keyboards keep a playable stretch in the middle.
(typeof window==="undefined"?globalThis:window).PianoWrap = class PianoWrap {
  static scales = ['D♭ / B♭m','A♭ / Fm','E♭ / Cm','B♭ / Gm','F / Dm','C / Am',
    'G / Em','D / Bm','A / F♯m','E / C♯m','B / G♯m','F♯ / D♯m'];

  constructor(profile, emit) {
    this.profile = profile;
    profile.scales ??= [-1,-1];
    this.emit = emit;
    this.part = 'lower';
    this.held = new Map();
    this.presets = new Map();
    this.latched = this.pedal = this.sustained = this.record = false;
  }

  get active() {
    return this.latched || this.pedal;
  }

  get choosing() {
    return this.active && Array.from(this.held.values()).includes('Scale');
  }

  // The mode table spells each natural degree with its signature accidental.
  accidental(n) {
    const p = this.profile;
    const value = p.scales[+(n >= p.split)];
    if (value < 0) return 0;
    const order = value < 5 ? [11,4,9,2,7] : [5,0,7,2,9,4];
    return order.slice(0, Math.abs(value-5)).includes(n%12) ? Math.sign(value-5) : 0;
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
    if (count < 88) {
      if (i === count-8) return 'Scale';
      if (this.choosing) {
        if (i < 5) return 'Value ' + i;
        if (i >= count-7) return 'Value ' + (12+i-count);
      }
    }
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
    } else if (label === 'Scale') {
      message = 'Hold Scale and tap a signature for the ' + hand + ' part';
    } else if (label.startsWith('Value ')) {
      if (!this.choosing) {
        this.emit('message','Hold Scale first');
        return;
      }
      const value = Number(label.slice(6));
      p.scales[index] = value;
      message = hand + ' · ' + PianoWrap.scales[value];
    } else if (label.startsWith('Preset ')) {
      if (held('Store')) {
        this.presets.set(label, {
          lower: p.lower, upper: p.upper, split: p.split, transpose: p.transpose.slice(),
          scales: p.scales.slice()
        });
        message += ' saved';
      } else if (this.presets.has(label)) {
        const saved = this.presets.get(label);
        Object.assign(p, saved, {transpose: saved.transpose.slice(), scales: saved.scales?.slice() ?? [-1,-1]});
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
    if (press === 'Scale') this.emit('change');
    if (Array.isArray(press) && !this.sounding(...press)) this.emit('note', press[0], press[1], 0);
  }

  sounding(track,pitch) {
    for (const press of this.held.values())
      if (press[0] === track && press[1] === pitch) return true;
    return false;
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
      const pitch = n + this.accidental(n) + p.transpose[upper ? 1 : 0];
      if (pitch < 0 || pitch > 127) return;
      const track = upper ? p.upper : p.lower;
      const shared = this.sounding(track,pitch);
      this.held.set(id, [track, pitch]);
      if (!shared) this.emit('note', track, pitch, v);
    }
  }
};
