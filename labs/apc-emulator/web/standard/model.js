'use strict';
// The same 40 addresses drive the annotated view and APC LED feedback.
const range = n => Array.from({length:n}, (_, i) => i);
const padNumber = i => String(i + 1).padStart(2, '0');
const clamp = (x, a, b) => Math.min(b, Math.max(a, x));
const pitch = n => ['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'][n%12] + (Math.floor(n/12)-1);
const pages = ['Play','Assign','Steps','MIDI','Audio','Files','System'];
const ports = ['USB 1','USB 2','USB 3','USB 4','Host A','Host B','DIN','Host C'];
const midiSources = ['APC', ...ports.slice(0,7)];
const buses = ['Codec','USB A','USB B','TDM 01','TDM 02','TDM 03','TDM 04'];
const programs = [
  ['Felt','Rhodes','Piano','Organ','Reed','Glass','Clav','Mallet'],
  ['FM bell','Flute','Brass','String','Choir','Warm','Pluck','Bass'],
  ['Chime','Lead','Pulse','Noise','Square','Round','Wire','Air'],
  ['Kick','Snare','Hat','Tom','Kit','Grain','Dust','Harp'],
  ['Celesta','Tines','Chapel','Wurli','Vox','Tone','Halo','Koto'],
  ['Oboe','Viola','Flutes','Sax','Horn','Violin','Choirs','Drone'],
  ['Gong','Neon','Growl','Fuzz','Laser','Sub','Harsh','Orbit'],
  ['Tabla','Clap','Shaker','Conga','Drums','Bowl','Rain','Kalimba']
].flat();
const voices = [...programs, ...ports];
const midiFx = ['Oct +','Oct −','5th ↑','Soft','Hard','5th ↓','3rd ↑','Fixed'];
const audioFx = ['Filter','Drive','Echo','Room','Bright','Dark','Left','Right'];
const families = ['Keys','Tones','Synth','Hits','MIDI'];
const banks = ['Flash','SD · 01','SD · 02'];
const isMidi = id => id >= programs.length;
const isKit = id => id === 28 || id === 60;
const family = id => isMidi(id) ? 4 : Math.floor(id/8)%4;
const bankIDs = b => [...range(32).map(i => b===0 ? i : b===1 ? i+32 : i%2 ? i+32 : i), ...range(8).map(i=>64+i)];
const defaults = [0,8,2,3,4,9,10,11,12,13,14,15,28,29,64,68];
function initialSlot(i){
  const layers = [...defaults];
  if(i===9) [layers[0],layers[12]] = [28,0];
  return {layers, inserts:[0,2,3,1,0,1,2,3], enabled:i===0?[0,1,7]:[], active:[], limit:4, volume:0.72};
}
function initialRack(){
  return {
    slots:range(16).map(initialSlot),
    follow:true,
    midi:[],
    audio:range(16).map(i=>({from:i,to:0,fx:[]}))
  };
}
const patternNames=['A','B','C','D','E'];
const blankPattern=()=>range(32).map(()=>[]);
function emptySong(tempo){
  return {tempo,patterns:range(16).map(()=>patternNames.map(blankPattern)),selected:Array(16).fill(0)};
}
function initialSong(){
  const s=emptySong(108);
  [60,64,67,71,72,67,64,62,57,60,64,67,71,67,64,59].forEach((n,i)=>{
    s.patterns[0][0][i*2]=[{n,v:90}];
  });
  return s;
}
function pattern(i=slot){ return song.patterns[i][song.selected[i]]; }
function restoreSong(file){
  if(file.version===2) return file.data;
  const s=emptySong(file.data.tempo);
  file.data.steps.forEach((row,i)=>{
    s.patterns[i][0]=row.map(n=>n===null?[]:[{n,v:90}]);
  });
  return s;
}
function transform(note, velocity, fx){
  for(const {effect:id,params} of fx){
    note=clamp(note+(params.semitones??0),0,127);
    if(id===3) velocity=Math.max(1,Math.round(velocity*.5));
    if(id===4) velocity=Math.min(127,velocity*2);
    if(id===7) velocity=96;
  }
  return {note, velocity};
}
const available = id => id !== null && (sd || id<32 || isMidi(id));
let rack=initialRack(), song=initialSong(), sd=true, bank=0, slot=0;
const part = () => rack.slots[slot];
const cable = (type, from, to) => rack[type].find(r=>r.from===from && r.to===to);
const endpointLabel=n=>n.startsWith('tdm:')?busLabel(+n.slice(4)):'Slot '+padNumber(+n.slice(5));
const sourceName = (type,n) => typeof n==='string'?endpointLabel(n):type==='midi'?midiSources[n]:n<16?'Slot '+padNumber(n):buses[n-16]+' in';
const targetName = (type,n) => typeof n==='string'?endpointLabel(n):type==='midi'?(n<16?'Slot '+padNumber(n):ports[n-16]):buses[n];
function toggle(list,i) {
  const pos=list.indexOf(i);
  if(pos===-1) list.push(i); else list.splice(pos,1);
}

// Only restore complete snapshots. A stale browser save must not tear down
// the active session before the player knows if it can be opened.
function validFile(type,file){
  const int=(v,n)=>Number.isInteger(v)&&v>=0&&v<n;
  const vector=(v,n,f)=>Array.isArray(v)&&v.length===n&&v.every(f);
  const indices=(v,n)=>Array.isArray(v)&&new Set(v).size===v.length&&v.every(i=>int(i,n));
  const endpoint=(key,type,out)=>{
    if(typeof key==='number') return int(key,type==='midi'?(out?24:8):(out?7:23));
    if(typeof key!=='string') return false;
    if(/^slot:([0-9]|1[0-5])$/.test(key)) return (type==='audio')===out;
    return /^tdm:([1-9]|[12][0-9]|3[0-2])$/.test(key)&&(type==='midi'||+key.slice(4)>4);
  };
  const routes=(v,type)=>Array.isArray(v)&&v.every(r=>endpoint(r?.from,type,false)&&
    endpoint(r.to,type,true)&&indices(r.fx,8))&&new Set(v.map(r=>r.from+'>'+r.to)).size===v.length;
  if(type==='song' && file?.version===2){
    const s=file.data;
    const validHit=h=>int(h?.n,128)&&int(h.v,128)&&h.v>0;
    const cell=hits=>Array.isArray(hits)&&hits.length<=4&&hits.every(validHit);
    return int(s?.tempo,201)&&s.tempo>=45&&vector(s.selected,16,i=>int(i,patternNames.length))&&
      vector(s.patterns,16,row=>vector(row,patternNames.length,seq=>vector(seq,32,cell)));
  }
  if(!(file?.version===1||(type==='rack'&&file?.version===2))||!file.data) return false;
  const x=file.data;
  if(type==='song') return int(x.tempo,201)&&x.tempo>=45&&vector(x.steps,16,row=>vector(row,32,v=>v===null||int(v,128)));
  if(typeof x.follow!=='boolean'||!routes(x.midi,'midi')||!routes(x.audio,'audio')) return false;
  try{channelTable(x)}catch{return false}
  return vector(x.slots,16,s=>int(s?.limit,9)&&s.limit>0&&Number.isFinite(s.volume)&&s.volume>=0&&s.volume<=1&&
      (s.sequence===undefined||typeof s.sequence==='boolean')&&
      (s.values===undefined||vector(s.values,8,(v,i)=>v===null||Number.isInteger(v)&&
        (i<4?v>=-24&&v<=24:v>=100&&v<=8000)))&&
      vector(s.layers,16,v=>v===null||int(v,voices.length))&&vector(s.inserts,8,v=>v===null||int(v,8))&&
      indices(s.enabled,16)&&s.enabled.every(i=>s.layers[i]!==null)&&
      indices(s.active,8)&&s.active.every(i=>s.inserts[i]!==null));
}
