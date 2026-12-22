// Jill's P-85 Wrap chart. Input time is monotonic milliseconds. No DOM or
// device handles here, so the same gestures can run against a virtual clock.
(function (host) {
const voices = ['Kit','Bass','Reed','Pad','Lead','Bell','Pluck','Organ'];
const signatures = ['D♭ / B♭m','A♭ / Fm','E♭ / Cm','B♭ / Gm','F / Dm','C / Am',
  'G / Em','D / Bm','A / F♯m','E / C♯m','B / G♯m','F♯ / D♯m'];
const tempos = [60,80,100,120,200];
const meters = ['7/8','4/4','6/8','3/4','2/4'];
const numeric = ['Output','Channel','Bank low','Bank high'];
const pitch = ['Voice −','Voice +','Reset pitch','−12','+12','−1','+1'];
const rhythm = ['Drums','Beat 1','Beat 2','Beat 3','Beat 4','Beat 5','Click','Meter'];
const arps = ['Arp','Arp 1','Arp 2','Arp 3','Arp 4'];
const hands = ['Lower','Store','Upper','Preset 1'];
const pages = ['Tone','Routing & arp','Rhythm','Presets 1–8','Presets 9–16','Presets 17–24'];
const range = n => Array.from({length:n}, (_,i)=>i);
const clone = x => JSON.parse(JSON.stringify(x));
const clamp = (n,low,high) => Math.min(high,Math.max(low,n));
const defaults = () => ({
  scales:[-1,-1], transpose:[0,0], lower:1, upper:2, split:60,
  outputs:[0,0], channels:[0,1], banks:[0,0], arpOn:[false,false], arpSlot:[0,0]
});
const pulseDefaults = () => ({tempo:120,meters:[1],accents:[9,1,9,1,1]});
const factory = [
  [[0,36],[4,38],[8,36],[12,38]],
  range(8).map(i=>[i*2,i===7?46:42]),
  [[0,41],[3,45],[6,47],[10,50],[14,45]],
  [[2,39],[6,39],[9,39],[12,39],[15,39]],
  [[0,56],[3,56],[7,56],[10,56],[13,56]]
];
const drums = [
  'High Q','Slap','Scratch ↑','Scratch ↓','Sticks','Square click','Click','Bell',
  'Acoustic kick','Kick','Side stick','Snare','Clap','E. snare','Floor tom L','Closed hat',
  'Floor tom H','Pedal hat','Tom L','Open hat','Tom LM','Tom HM','Crash 1','Tom H',
  'Ride 1','China','Ride bell','Tambourine','Splash','Cowbell','Crash 2','Vibra-slap','Ride 2',
  'Bongo H','Bongo L','Conga mute','Conga H','Conga L','Timbale H','Timbale L',
  'Agogo H','Agogo L','Cabasa','Maracas','Whistle S','Whistle L','Guiro S','Guiro L',
  'Claves','Block H','Block L','Cuica mute','Cuica open','Triangle mute','Triangle','Shaker',
  'Jingle bell','Bell tree','Castanets','Surdo mute','Surdo'
];
// Pocket has eight groups of eight percussion voices. Keep GM addresses for
// stored events and external MIDI. Translate only at the local synth boundary.
const kit = [
  50,57,51,59,39,42,43,49,44,36,39,37,45,53,48,38,40,46,52,54,60,68,62,76,
  70,78,58,87,86,66,94,47,98,65,57,55,73,81,69,61,74,82,63,71,90,75,79,95,
  99,91,83,77,85,50,58,87,90,98,67,48,56
];

class PianoWrap {
  constructor(profile, emit, now = ()=>performance.now()) {
    this.profile = profile;
    const init = Object.assign(defaults(),pulseDefaults(),{
      arpPatterns:[[],[]], beats:factory.map(pattern=>pattern.map(([step,n])=>[step,n,90])),
      drumBase:36
    });
    for (const [k,v] of Object.entries(init)) if (profile[k] == null) profile[k] = v;
    this.emit = emit;
    this.now = now;
    this.part = 'lower';
    this.page = 0;
    this.held = new Map();
    this.notes = new Map();
    this.sustainRoutes = new Map();
    this.patches = new Map();
    this.taps = new Map();
    this.presets = new Map(profile.presets);
    this.latched = this.pedal = this.sustained = this.record = false;
    this.drumming = this.click = false;
    this.running = new Map();
    this.cursors = [0,0];
    this.step = 0;
    this.next = null;
    this.capture = null;
    this.lastProgram = this.lastTap = null;
  }

  get active() { return this.latched || this.pedal; }
  get hand() { return +(this.part==='upper'); }
  get short() { return this.profile.count<88; }
  get choosing() { return this.active && !!this.find('Scale'); }
  get bar() {
    const m = this.profile.meters[0];
    return parseInt(meters[m],10) * (meters[m].endsWith('8') ? 2 : 4);
  }
  find(label) {
    for (const press of this.held.values()) if (press.label===label) return press;
  }
  changed(message) {
    this.emit('change');
    if (message) this.emit('message',message);
  }
  modifier(on) {
    this.latched = !!on;
    this.changed();
  }
  accidental(n) {
    const p = this.profile;
    const value = p.scales[+(n >= p.split)];
    if (value < 0) return 0;
    const order = value < 5 ? [11,4,9,2,7] : [5,0,7,2,9,4];
    return order.slice(0, Math.abs(value-5)).includes(n%12) ? Math.sign(value-5) : 0;
  }

  get kitMode() { return this.drumming || !!(this.capture && this.capture.press.pattern==='beat'); }
  get editing() { return this.active || this.kitMode || !!this.find('Click') || !!this.find('Meter'); }

  // Compact layouts use the same physical edges on every page. The centre
  // never becomes a value keypad, even while entering a 4-bit number.
  role(n) {
    const {first,count} = this.profile;
    const i = n-first, end = i-count+8;
    if (i<0 || i>=count) return '';
    const pad = this.short ? end : i-80;
    const beat = pad-1;
    if (beat>=0 && beat<5 && (this.find('Click') || this.find('Meter')))
      return this.panelLabel(rhythm[pad]);
    if (this.find('Meter') && !this.find('Click')) {
      if (this.short && i===4) return 'Page';
      const index = this.short ? (i<4 ? i+(this.find('Page')?4:0) : -1) : i-63;
      if (index>=0 && index<7) return 'Accent '+(index+1);
    }
    if (this.kitMode) {
      if (pad>=0) return rhythm[pad];
      if (this.short && i<2) return i ? 'Kit +':'Kit −';
      return '';
    }
    const entering = numeric.some(label=>this.find(label));
    if (this.short) {
      if (this.choosing) {
        if (i<5) return 'Value '+i;
        if (end>0) return 'Value '+(4+end);
      }
      if (i===4) return 'Page';
      if (entering && end>=0) return 'Value '+(end+(this.find('Page')?8:0));
      if (i<4) return this.page===1 ? numeric[i] : hands[i];
      if (end<0) return '';
      if (this.page===0) return end===0 ? 'Scale' : pitch[end-1];
      if (this.page===1) return arps[end] || ['Lower','Upper','Drums'][end-5];
      if (this.page===2) return rhythm[end];
      return 'Preset '+((this.page-3)*8+end+1);
    }
    if (i<3) return hands[i];
    if (i<27) return 'Preset '+(i-2);
    if (i<51) return '';
    if (i<55) return numeric[i-51];
    if (i<62) return pitch[i-55];
    if (i===62) return 'Scale';
    if (i<75 || (entering && i<79)) return 'Value '+(i-63);
    return i<80 ? arps[i-75] : rhythm[pad];
  }

  drumKey(n) {
    const p=this.profile;
    return this.short ? p.drumBase+n-p.first-2 : n-p.first+21;
  }
  // Eight local timbres. Rotate the assignment for each 16-program bank
  // so a quick program jump also changes the local instrument.
  track(program) { return (program+(program>>4))%8; }
  voice(index) { return voices[this.track(index)]; }
  // Bank MSB, bank LSB and program must precede the first attack on a
  // destination, including when both hands share the same MIDI channel.
  setup(h) {
    const p=this.profile, out=p.outputs[h], ch=p.channels[h];
    if (out<2) return;
    const bank=p.banks[h], program=h?p.upper:p.lower;
    const dest=out+':'+ch, patch=bank*128+program;
    if (this.patches.get(dest)===patch) return;
    this.patches.set(dest,patch);
    this.emit('midi',out,[176+ch,0,bank>>7]);
    this.emit('midi',out,[176+ch,32,bank&127]);
    this.emit('midi',out,[192+ch,program]);
    if (this.sustained) this.sendPedal(out,ch);
  }
  sendPedal(out,ch) {
    if (this.sustainRoutes.has(out+':'+ch)) return;
    this.sustainRoutes.set(out+':'+ch,[out,ch]);
    this.emit('midi',out,[176+ch,64,127]);
  }
  sustain(on) {
    if (on===this.sustained) return;
    this.sustained=on;
    this.emit('sustain',on?127:0);
    if (on) {
      const p=this.profile;
      p.outputs.forEach((out,h)=>{ if(out>=2) this.sendPedal(out,p.channels[h]); });
      for (const note of this.notes.values()) if (note.out>=2) this.sendPedal(note.out,note.ch);
    } else {
      for (const [out,ch] of this.sustainRoutes.values()) this.emit('midi',out,[176+ch,64,0]);
      this.sustainRoutes.clear();
    }
  }

  // Remember the destination chosen at note-on. Shared pitches have one
  // sounding voice until the last physical or clock-generated owner lets go.
  start(owner,h,n,v,drum=false,local=false) {
    if (n<0 || n>127) return;
    const p=this.profile, out=local ? 1 : p.outputs[h];
    const ch=drum ? 9 : p.channels[h];
    const track=drum || out===1 ? 0 : this.track(h?p.upper:p.lower);
    const pitch=out<2 && (drum || out===1) ? kit[n-27] : n;
    if (pitch==null) return;
    const id=out>=2 ? 'm'+out+':'+ch+':'+pitch : track+':'+pitch;
    const existing=this.notes.get(id);
    owner.note=id;
    if (existing) {
      existing.refs++;
      // A loop may strike a drum again while its physical key is still down.
      if (out>=2 || track!==0) return;
    }
    else this.notes.set(id,{out,ch,track,pitch,refs:1});
    if (out>=2) {
      if (!drum) this.setup(h);
      this.emit('midi',out,[144+ch,pitch,v]);
    } else this.emit('note',track,pitch,v);
  }
  stop(owner) {
    const id=owner.note, note=this.notes.get(id);
    delete owner.note;
    if (!note || --note.refs) return;
    this.notes.delete(id);
    const {out,ch,track,pitch}=note;
    if (out>=2) this.emit('midi',out,[128+ch,pitch,0]);
    else this.emit('note',track,pitch,0);
  }
  strike(n,v,local=false,hand=this.hand) {
    const owner={};
    this.start(owner,hand,n,v,true,local);
    this.stop(owner);
    this.emit('flash',n,v);
  }
  reset() {
    // Cancel pending holds rather than interpreting a disconnect as a tap.
    this.capture=null;
    this.running.clear();
    this.taps.clear();
    this.patches.clear();
    this.click=this.drumming=false;
    this.next=null;
    this.gates=null;
    this.step=0;
    this.lastProgram=this.lastTap=null;
    this.cursors=[0,0];
    for (const id of this.notes.keys()) {
      this.notes.get(id).refs=1;
      this.stop({note:id});
    }
    this.held.clear();
    this.sustain(false);
    this.pedal=this.record=false;
    this.modifier(false);
  }

  preset(label) {
    const p=this.profile;
    if (this.find('Store')) {
      const state={};
      for (const k of Object.keys(defaults())) state[k]=clone(p[k]);
      this.presets.set(label,state);
      return label+' saved';
    }
    if (!this.presets.has(label)) return label+' empty';
    Object.assign(p,defaults(),clone(this.presets.get(label)));
    p.split=clamp(p.split,p.first+1,p.first+p.count-1);
    for (const h of [0,1]) if (!p.arpOn[h]) this.leaveArp(h);
    this.setup(0);
    this.setup(1);
    return label+' recalled';
  }

  value(value,time) {
    const p=this.profile, h=this.hand;
    if (this.choosing && value<12) {
      p.scales[h]=value;
      return this.part+' · '+signatures[value];
    }
    const label=numeric.find(name=>this.find(name));
    if (!label) return 'Hold Output, Channel, Bank or Scale first';
    const selector=this.find(label);
    if (label==='Output') p.outputs[h]=value;
    if (label==='Channel') p.channels[h]=value;
    if (label==='Bank low') p.banks[h]=(p.banks[h]&~15)+value;
    if (label==='Bank high') {
      selector.high = selector.digit===value && time-selector.time<320
        ? Math.min(1023,selector.high+16) : value;
      selector.digit=value;
      selector.time=time;
      p.banks[h]=selector.high*16+(p.banks[h]&15);
    }
    this.setup(h);
    if (label==='Output') return value===0?'Local sound':value===1?'Drums':'MIDI out '+value;
    return label==='Channel' ? 'Channel '+(value+1) : 'Bank '+p.banks[h];
  }
  program(label,time) {
    const p=this.profile, part=this.part;
    const last=this.lastProgram;
    const sign=label==='Voice +'?1:-1;
    if (this.find('Voice −') && this.find('Voice +')) {
      p[part]=0;
      this.lastProgram=null;
    } else {
      const quick=last && last.part===part && last.sign===sign && time-last.time<320;
      const base=quick ? last.base : p[part], count=quick ? last.count+1 : 1;
      p[part]=clamp(base+sign*(count===1?1:16*(count-1)),0,127);
      this.lastProgram={time,part,base,count,sign};
    }
    this.setup(this.hand);
    return part+' · program '+p[part]+' · '+this.voice(p[part]);
  }

  command(press,time) {
    const {label}=press, p=this.profile, h=this.hand;
    const slot=Number(label.split(' ')[1])-1;
    let message=label;
    if (!pitch.slice(0,2).includes(label)) this.lastProgram=null;
    if (label==='Lower' || label==='Upper') {
      this.part=label.toLowerCase();
      if (this.latched && this.find('Lower') && this.find('Upper')) {
        this.latched=false;
        message='Commands unlocked';
      }
    } else if (label==='Page') {
      if (!this.find('Meter') && !numeric.some(name=>this.find(name))) this.page=(this.page+1)%pages.length;
      message=pages[this.page];
    } else if (label.startsWith('Preset ')) message=this.preset(label);
    else if (label==='Store') message='Hold and tap a preset';
    else if (label==='Scale') message='Hold and choose a signature for '+this.part;
    else if (numeric.includes(label)) message='Hold and tap 0–15'+(this.short?' · hold Page for 8–15':'');
    else if (label.startsWith('Value ')) message=this.value(slot+1,time);
    else if (label.startsWith('Voice')) message=this.program(label,time);
    else if (label==='Reset pitch' || /^[−+]/.test(label)) {
      const delta=Number(label.replace('−','-'));
      p.transpose[h]=delta ? clamp(p.transpose[h]+delta,-48,48) : 0;
      message=this.part+' pitch '+p.transpose[h];
    } else if (label==='Arp') {
      p.arpOn[h]=!p.arpOn[h];
      if (!p.arpOn[h]) this.leaveArp(h);
      else for (const key of this.held.values()) {
        if (key.hand===h && key.pitch!=null && !key.escape && !key.arp) {
          this.stop(key);
          key.arp=true;
        }
      }
      this.cursors[h]=0;
      message=this.part+' arp '+(p.arpOn[h]?p.arpSlot[h]+1:'off');
    } else if (/^(Arp|Beat) /.test(label)) {
      press.pattern=label.startsWith('Arp')?'arp':'beat';
      press.slot=slot;
      press.hand=h;
      message=label+' · tap to '+(press.pattern==='arp'?'select':'start or stop')+' · hold to record';
    } else if (label==='Drums') {
      this.drumming=!this.drumming;
      message=this.drumming?'GM drums · play 27–87':'Drums off';
    } else if (label.startsWith('Kit ')) {
      p.drumBase=clamp(p.drumBase+(label==='Kit +'?12:-12),27,84);
      message='First drum · '+p.drumBase;
    } else if (label==='Click') {
      this.lastTap=null;
      message='Tap for click · hold for tempo';
    } else if (label==='Meter') {
      const click=this.find('Click');
      if (click) {
        click.used=press.used=true;
        const interval=time-this.lastTap;
        if (this.lastTap!==null && interval>=250 && interval<=2000)
          p.tempo=Math.round(60000/interval);
        this.lastTap=time;
        p.savedPulse={tempo:p.tempo,meters:p.meters.slice(),accents:p.accents.slice()};
        message='Stored '+p.tempo+' BPM · '+p.meters.map(i=>meters[i]).join(' + ');
      } else message='Hold and choose meters or accents';
    } else if (label.startsWith('BPM ')) {
      this.find('Click').used=true;
      p.tempo=slot+1;
    } else if (label.startsWith('Time ')) {
      const meter=this.find('Meter');
      meter.used=true;
      const i=meters.indexOf(label.slice(5));
      const chord=[...this.held.values()].filter(x=>x.label && x.label.startsWith('Time '));
      p.meters=[...new Set(chord.map(x=>meters.indexOf(x.label.slice(5))))];
      this.step=0;
      message=p.meters.map(k=>meters[k]).join(' + ')+' · '+meters[i]+' selected';
    } else if (label.startsWith('Accent ')) {
      this.find('Meter').used=true;
      for (const i of p.meters) if (slot<parseInt(meters[i],10)) p.accents[i]^=1<<slot;
      message='Accents · '+p.meters.map(i=>this.accentText(i)).join(' + ');
    }
    this.changed(message);
  }

  accentText(i) {
    return range(parseInt(meters[i],10)).map(k=>this.profile.accents[i]&(1<<k)?'●':'·').join('');
  }

  // One quantized bar per recording. Arps retain intervals from the first
  // strike. Each held key can therefore play back the phrase in a new key.
  arm(press) {
    press.used=true;
    if (this.capture) { this.emit('message','Finish recording '+this.capture.press.label+' first'); return; }
    this.capture={press,events:[],start:null};
    this.changed('Recording '+press.label+' · play, then release the pattern key');
  }
  write(n,v,time) {
    const cap=this.capture;
    if (cap.start===null) { cap.start=time; cap.root=n; }
    const step=Math.round((time-cap.start)*this.profile.tempo/15000)%this.bar;
    const key=cap.press.pattern==='arp'?n-cap.root:n;
    const old=cap.events.find(hit=>hit[0]===step && hit[1]===key);
    if (old) old[2]=v;
    else cap.events.push([step,key,v]);
  }
  finish(press) {
    const p=this.profile, {pattern,hand,slot}=press;
    if (this.capture && this.capture.press===press) {
      const {events}=this.capture;
      this.capture=null;
      if (!events.length) { this.changed(press.label+' unchanged'); return; }
      if (pattern==='arp') {
        p.arpPatterns[hand][slot]=events;
        p.arpSlot[hand]=slot;
        p.arpOn[hand]=true;
        this.cursors[hand]=0;
      } else {
        p.beats[slot]=events;
        this.running.set(slot,hand);
        this.step=0;
      }
      this.changed(press.label+' saved · '+events.length+' hits');
    } else if (!press.used) {
      if (pattern==='arp') {
        p.arpSlot[hand]=slot;
        this.cursors[hand]=0;
      } else if (this.running.has(slot)) this.running.delete(slot);
      else this.running.set(slot,hand);
      this.changed(press.label+(pattern==='arp'?' selected':this.running.has(slot)?' playing':' stopped'));
    }
  }

  chord(h) {
    return [...this.held.values()].filter(a=>a.arp && a.hand===h).sort((a,b)=>a.pitch-b.pitch);
  }
  leaveArp(h) {
    for (const gate of this.gates || []) if (gate.hand===h) this.stop(gate);
    for (const key of this.chord(h)) {
      key.arp=false;
      this.start(key,h,key.pitch,key.v);
    }
    this.cursors[h]=0;
  }
  playArp(h) {
    const chord=this.chord(h);
    if (!chord.length) return;
    const p=this.profile, cursor=this.cursors[h]++, slot=p.arpSlot[h];
    const recorded=p.arpPatterns[h][slot];
    const attack=(key,n,v)=>{
      const owner={hand:h};
      this.start(owner,h,n,v);
      this.gates.push(owner);
      this.emit('pulse',key.n);
    };
    if (recorded) {
      for (const [step,delta,v] of recorded) if (step%this.bar===cursor%this.bar)
        for (const key of chord) attack(key,key.pitch+delta,Math.max(1,Math.round(v*key.v/127)));
    } else {
      const size=chord.length, index=cursor%size;
      const bounce=cursor%Math.max(1,2*size-2);
      const key=chord[[index,size-1-index,bounce<size?bounce:2*size-2-bounce,index][slot]];
      attack(key,key.pitch+(slot===3 && Math.floor(cursor/size)%2 ? 12:0),key.v);
    }
  }
  advance(time=this.now()) {
    for (const press of this.held.values()) {
      if (press.used || time-press.at<450) continue;
      if (press.pattern) this.arm(press);
      if (press.escape) {
        press.used=true;
        this.latched=true;
        this.page=0;
        this.changed('Commands locked · Lower + Upper to exit');
      }
    }
    for (const [id,tap] of this.taps) if (tap.until<=time) {
      this.stop(tap);
      this.taps.delete(id);
    }
    if (this.gates && time>=this.gateEnd) {
      for (const owner of this.gates) this.stop(owner);
      this.gates=null;
    }
    const ticking=this.click || this.running.size || this.chord(0).length || this.chord(1).length;
    if (!ticking) {
      if (this.next!==null) this.emit('step',-1);
      this.next=null;
      this.step=0;
      return;
    }
    if (this.next!==null && time<this.next) return;
    const p=this.profile, interval=15000/p.tempo;
    // Do not burst old events after the browser falls behind.
    if (this.next===null || time-this.next>interval) this.next=time;
    this.next+=interval;
    this.gateEnd=time+interval*0.72;
    if (this.gates) for (const owner of this.gates) this.stop(owner);
    this.gates=[];
    this.playArp(0);
    this.playArp(1);
    for (const [i,hand] of this.running) {
      for (const [step,n,v] of p.beats[i]) if (step%this.bar===this.step%this.bar) this.strike(n,v,false,hand);
    }
    if (this.click) for (const i of p.meters) {
      const unit=meters[i].endsWith('8')?2:4;
      if (this.step%unit) continue;
      const beat=(this.step/unit)%parseInt(meters[i],10);
      const loud=p.accents[i]&(1<<beat);
      this.strike(loud?34:33,loud?106:57,true);
    }
    this.emit('step',this.step%this.bar);
    this.step++;
  }

  release(id,time) {
    const press=this.held.get(id);
    if (!press) return;
    this.held.delete(id);
    this.stop(press);
    if (press.escape && !press.used) {
      this.start(press,1,press.pitch,press.v);
      press.until=time+75;
      this.taps.set(id,press);
    }
    if (press.arp && !this.chord(press.hand).length) {
      this.cursors[press.hand]=0;
      for (const gate of this.gates || []) if (gate.hand===press.hand) this.stop(gate);
    }
    const label=press.label;
    if (!label) return;
    if (press.pattern) this.finish(press);
    else if (label==='Click' && !press.used && time-press.at<450) {
      this.click=!this.click;
      this.changed(this.click?'Click on':'Click off');
    } else if (label==='Meter' && !press.used && this.profile.savedPulse && time-press.at>=450) {
      Object.assign(this.profile,clone(this.profile.savedPulse));
      this.changed('Stored pulse recalled');
    } else if (['Click','Meter','Scale','Page',...numeric].includes(label)) this.changed();
  }

  panelLabel(label) {
    if (label.startsWith('Beat ')) {
      const i=Number(label.slice(5))-1;
      if (this.find('Click')) return 'BPM '+tempos[i];
      if (this.find('Meter')) return 'Time '+meters[i];
    }
    return label;
  }

  // Direct buttons use the same hold, cancellation and release logic.
  control(label,down) {
    const id='control:'+label, time=this.now();
    this.advance(time);
    if (!down) return this.release(id,time);
    if (this.held.has(id)) return;
    const press={label:this.panelLabel(label),at:time};
    this.held.set(id,press);
    this.command(press,time);
  }

  input(status,n,v,source=0) {
    const time=this.now(), p=this.profile, kind=status&240;
    if (kind!==176 && kind!==144 && kind!==128) return;
    this.advance(time);
    if (kind===176) {
      const down=v>=64;
      if (n===120 || n===123) { this.reset(); return; }
      if (p.pedals>=2 && n===p.modifier) {
        this.pedal=down;
        this.changed();
      } else if (p.pedals>=1 && n===p.sustain) this.sustain(down);
      else if (p.pedals>=3 && n===p.middle) {
        if (p.recordPedal && down && !this.record) this.emit('transport',93);
        this.record=down;
      }
      return;
    }
    const id=source*2048+(status&15)*128+n;
    this.release(id,time);
    if (kind===128 || !v || n<p.first || n>=p.first+p.count) return;
    if (this.taps.has(id)) {
      this.stop(this.taps.get(id));
      this.taps.delete(id);
    }
    const recording=this.capture && this.capture.press.pattern;
    const drum=recording==='beat' || this.drumming;
    const label=this.editing ? this.role(n) : '';
    const press={n,v,at:time};
    this.held.set(id,press);
    if (drum && !label) {
      const key=this.drumKey(n);
      if (!drums[key-27]) return;
      if (recording==='beat') this.write(key,v,time);
      this.start(press,recording==='beat'?this.capture.press.hand:this.hand,key,v,true);
      this.emit('flash',key,v);
    } else if (label) {
      press.label=label;
      this.command(press,time);
    } else {
      const h=+(n>=p.split);
      press.pitch=n+this.accidental(n)+p.transpose[h];
      press.hand=h;
      if (p.pedals<2 && !this.editing && n===p.first+p.count-1) press.escape=true;
      else if (recording==='arp') {
        this.write(press.pitch,v,time);
        this.start(press,h,press.pitch,v);
      } else if (p.arpOn[h]) {
        press.arp=true;
        this.advance(time);
      } else this.start(press,h,press.pitch,v);
    }
  }
}
Object.assign(PianoWrap,{scales:signatures,meters,pages,drums});
host.PianoWrap=PianoWrap;
})(typeof window==='undefined'?globalThis:window);
