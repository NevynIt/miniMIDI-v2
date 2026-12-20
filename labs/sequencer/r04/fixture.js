// R04 • Glasshouse. The C++ player alone decides what is due.
// Here a test rack observes the actual callbacks. No audio, devices or timers.
const Glasshouse = (() => {
  const hz = 48000, step = 720000, beat = 4*step, bar = 4*beat;
  const kinds = ['tempo', 'instrument', 'effect', 'routes', 'parameter'];
  const bindings = {
    revision: 'glasshouse-1', hz, ticksPerQuarter: beat, quartersPerBar: 4, bars: 12,
    instrument: {1: {10: 'Felt', 11: 'Glass'}},
    effect: {1: {20: 'Room', 21: 'Echo'}},
    routes: {1: {
      0: {name: 'A', cables: ['track0 → guest A', 'fx1 → bus A']},
      1: {name: 'B', cables: ['track0 → guest B', 'fx1 → bus B']},
    }},
    fixed: ['track0 → instrument1 → fx1', 'track2 → bass', 'track5 → bell'],
    parameter: {1: 'Pan', 2: 'Colour'},
    range: [-10000, 10000],
  };
  const commands = ['load 0 42', 'tempo 120000', 'cues ' + 12*bar + ' 1'];
  const put = (tr, at, status, a, b = 0, gate = 0) =>
    commands.push(['put', tr, 0, at, gate, status + tr, a, b, 0].join(' '));
  const cue = (at, kind, ...values) =>
    commands.push(['cue', 0, at, kinds.indexOf(kind), ...values].join(' '));
  for (const tr of [0, 2, 5]) commands.push(['length', tr, 0, 12*bar, 1].join(' '));
  cue(0, 'tempo', 0, 120000);
  cue(0, 'instrument', 1, 10);
  cue(0, 'effect', 1, 20);
  cue(0, 'routes', 1, 0);
  cue(0, 'parameter', 1, 0);
  put(0, 0, 192, 7);
  put(0, 0, 176, 74, 28);
  put(0, 0, 144, 50, 84);  // D3, literal release at bar 3.
  put(0, 2*bar, 128, 50);
  commands.push('mix 5 0 100 0 0 0 0 0 1 ' + 3*step);
  put(5, 14*step, 144, 76, 80, 3*step); // The gate and echo cross the jump.
  const change = 3*bar;
  for (const key of [57, 60, 64]) put(0, change-beat, 144, key, 72, 2*beat);
  put(2, change-beat, 144, 38, 90, 3*beat);
  // Deliberately scrambled. At bar 4 the slot, effect and group precede pan and MIDI.
  cue(change, 'parameter', 1, -8000, bar, 8000, 8);
  cue(change, 'routes', 1, 1);
  cue(change, 'effect', 1, 21);
  cue(change, 'instrument', 1, 11);
  cue(change, 'tempo', 0, 100000);
  cue(change+12345, 'parameter', 2, 3500); // Not aligned to a processing window.
  put(0, change, 192, 42);
  put(0, change, 176, 74, 96);
  put(0, change, 144, 72, 108, step);
  for (const [i, key] of [69, 64, 67, 74].entries())
    put(0, change+(i+1)*beat, 144, key, 88, 2*step);
  put(0, 8*bar, 144, 69, 112, 2*step);
  const paths = {
    straight: ['play', 'advance 921600'],
    jump: ['play', 'advance 96000', 'seek 128', 'advance 48000']
  };

  function call(engine, cmd, details = 0) {
    return JSON.parse(engine.ccall('run', 'string', ['string', 'number'], [cmd, details]));
  }
  function* actions(s) {
    // Each cue carries the number of MIDI callbacks already issued in this call.
    let j = 0;
    const changes = s.changes || [];
    for (let i=0; i<=s.out.length; ++i) {
      while (j < changes.length && changes[j][0] === i) {
        const [,frame,tick,id,kind,target,value] = changes[j++];
        yield {frame,tick,id,kind:kinds[kind],target,value};
      }
      if (i < s.out.length) {
        const [frame,tick,track,port,status,a,b,source,id] = s.out[i];
        const kind = {128:'off',144:b?'on':'off',176:'cc',192:'pc'}[status & 240] || 'midi';
        yield {frame,tick,id,kind,track,port,status,a,b,source};
      }
    }
  }

  // This is a fixed test receiver. Its two guest ports have independent memories.
  // Never look up skipped rows. Changing a group updates both cable names in one step.
  class Rack {
    constructor(bpm = 120000) {
      this.state = {bpm, instrument:null, effect:null, group:0, pan:0, colour:0, heldD3:0, bass:0};
      this.guests = [{pc:null, cc74:null, held:[]}, {pc:null, cc74:null, held:[]}];
      this.events = [];
    }
    accept(e) {
      const {kind, target, value, track, a, b} = e;
      const s = this.state;
      const group = bindings.routes[1];
      let to;
      if (kind === 'tempo') s.bpm = value;
      if (kind === 'instrument' || kind === 'effect' || kind === 'routes') {
        if (bindings[kind][target]?.[value] == null) to = 'unbound';
        else s[kind === 'routes' ? 'group' : kind] = value;
      }
      if (kind === 'parameter') {
        const label = bindings.parameter[target];
        if (label) s[label.toLowerCase()] = value;
        else to = 'unbound';
      }
      const guest = this.guests[s.group];
      const delta = kind === 'on' ? 1 : kind === 'off' ? -1 : 0;
      if (track === 0) {
        to = 'slot1+guest' + group[s.group].name;
        if (kind === 'pc') guest.pc = a;
        if (kind === 'cc' && a === 74) guest.cc74 = b;
        if (delta > 0) guest.held.push(a);
        if (delta < 0 && guest.held.includes(a)) guest.held.splice(guest.held.indexOf(a), 1);
        if (a === 50) s.heldD3 = Math.max(0, s.heldD3 + delta);
      } else if (track === 2) {
        to = 'bass';
        s.bass = Math.max(0, s.bass + delta);
      } else if (track === 5) to = 'bell';
      else if (track != null) to = 'unbound';
      this.events.push({...e,to,...s, bus:group[s.group].name, pc:guest.pc, cc74:guest.cc74,
                        guestA:this.guests[0].held.join('+'), guestB:this.guests[1].held.join('+')});
    }
    ingest(cmd, s) {
      if (cmd.startsWith('seek ')) this.accept({frame:s.time[0], tick:s.time[1], kind:'jump'});
      for (const e of actions(s)) this.accept(e);
    }
  }
  return {hz, step, beat, bar, kinds, bindings, commands, paths, call, actions, Rack};
})();
if (typeof module !== 'undefined') module.exports = Glasshouse;
