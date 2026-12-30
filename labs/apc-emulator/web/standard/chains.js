'use strict';
// Ports belong to an instance. A generator, analyser, channel or return appears
// once even when it participates on both sides of the two routing matrices.
const moduleTypes={
  midiIn:      ['Physical MIDI input',{}, {out:'midi'},'M14'],
  midiOut:     ['Physical MIDI output',{in:'midi'}, {},'M14'],
  midiChannel: ['Logical MIDI channel',{in:'midi',polyphony:'parameter'}, {out:'midi'},'M13 M49'],
  sequencer:   ['Sequencer',{record:'midi',transport:'command'}, {play:'midi'},'M30 M31 M32'],
  analysis:    ['Sound analysis',{in:'audio'}, {events:'midi'},'M26 M66'],
  surface:     ['Control surface',{feedback:'midi'}, {keys:'midi',action:'command',value:'parameter'},'M39 M40'],
  buttons:     ['Button UI / HID',{}, {out:'midi'},'M41 M43'],
  leds:        ['LED UI',{in:'midi'}, {},'M42 M47'],
  generator:   ['Sound generator',{notes:'midi'}, {sound:'audio'},'M49 M50 M51 M52 M53 M56 M57 M59'],
  tdmMidi:     ['TDM MIDI channel',{write:'midi'}, {read:'midi'},'M11 H22'],
  midiDelay:   ['MIDI delay line',{write:'midi'}, {read:'midi'},'M36'],
  audioIn:     ['Physical audio input',{}, {out:'audio'},'H14 H18 H19'],
  audioOut:    ['Physical audio output',{in:'audio'}, {},'H15 H18 H19'],
  audioChannel:['Logical audio channel',{in:'audio',level:'parameter'}, {out:'audio'},'M20 M22'],
  tdmAudio:    ['TDM audio channel',{write:'audio'}, {read:'audio'},'M11 H22'],
  audioDelay:  ['Audio delay line',{write:'audio'}, {read:'audio'},'M21 M60'],
  midiMux:     ['MIDI MUX',{a:'midi',b:'midi'}, {out:'midi'},'M15'],
  midiDemux:   ['MIDI DEMUX',{in:'midi'}, {a:'midi',b:'midi'},'M15'],
  split:       ['Split',{in:'midi',key:'parameter'}, {low:'midi',high:'midi'},'M15'],
  filter:      ['MIDI filter',{in:'midi'}, {out:'midi'},'M18'],
  transpose:   ['Transpose',{in:'midi',semitones:'parameter'}, {out:'midi'},'M17'],
  arp:         ['Arpeggiator',{notes:'midi',clock:'command'}, {out:'midi'},'M35'],
  scale:       ['Scale',{in:'midi',root:'parameter'}, {out:'midi'},'M17'],
  audioMux:    ['Audio MUX',{a:'audio',b:'audio'}, {out:'audio'},'M20'],
  audioDemux:  ['Audio DEMUX',{in:'audio'}, {a:'audio',b:'audio'},'M20'],
  biquad:      ['Biquad',{in:'audio',cutoff:'parameter'}, {out:'audio'},'M55'],
  velocity:    ['Velocity map',{in:'midi'}, {out:'midi'},'M18'],
  drive:       ['Drive',{in:'audio'}, {out:'audio'},'M64'],
  pan:         ['Pan',{in:'audio'}, {out:'audio'},'M22'],
  room:        ['Room',{in:'audio'}, {out:'audio'},'M61']
};
// Six roles from the two routing tables. Modules can cover several roles.
const moduleRoles={
  'MIDI sources':'midiIn midiChannel sequencer analysis surface buttons tdmMidi midiDelay',
  'MIDI sinks':'midiOut midiChannel sequencer generator surface leds tdmMidi midiDelay',
  'MIDI effects':'midiMux midiDemux split filter transpose arp scale',
  'Audio sources':'audioIn audioChannel tdmAudio generator audioDelay',
  'Audio sinks':'audioOut audioChannel tdmAudio analysis audioDelay',
  'Audio effects':'audioMux audioDemux biquad'
};
const local=i=>'slot:'+i;
const busId=n=>'tdm:'+n;
const busLabel=n=>'TDM '+String(n).padStart(2,'0');
const shiftValues=[12,-12,7,0,0,-7,4,0];
const audioKinds=['biquad','drive','audioDelay','room','biquad','biquad','pan','pan'];
const effectKind=(audio,id)=>audio?audioKinds[id]:shiftValues[id]?'transpose':'velocity';
const signed=n=>n>0?'+'+n:String(n);
function insertName(s,i){
  const id=s.inserts[i];
  if(id===null) return 'Empty';
  const value=s.values?.[i];
  if(value!=null) return i<4?signed(value)+' st':(value>=1000?value/1000+'k':value)+' Hz';
  return (i<4?midiFx:audioFx)[id];
}
// Keep the first four audio shortcuts in existing files and on the Audio page.
// They address the exact same channels as the 32-channel TDM selector.
function busNumber(type,value,out){
  if(typeof value==='string') return value.startsWith('tdm:')?Number(value.slice(4)):0;
  if(type==='audio'&&value>=(out?3:19)) return value-(out?2:18);
  return 0;
}
function busAddress(type,n,out){
  return type==='audio'&&n<=4?n+(out?2:18):busId(n);
}
function channelTable(r){
  const table=new Map();
  for(const type of ['midi','audio']) for(const route of r[type]){
    for(const out of [true,false]){
      const number=busNumber(type,out?route.to:route.from,out);
      if(!number) continue;
      const ch=table.get(number)||{number,type,writer:null,readers:[]};
      if(ch.type!==type) throw Error(busLabel(number)+' already carries '+ch.type.toUpperCase()+'.');
      if(out){
        if(ch.writer!==null&&ch.writer!==route.from)
          throw Error(busLabel(number)+' already has a writer · '+sourceName(type,ch.writer)+'.');
        ch.writer=route.from;
      }else ch.readers.push(route.to);
      table.set(number,ch);
    }
  }
  return table;
}
function compileRack(r,focus,recording=false){
  const nodes=new Map(),edges=[],channels=channelTable(r);
  function node(id,kind,label,owner=null,extra={}){
    if(nodes.has(id)) return nodes.get(id);
    const [name,inputs,outputs,inventory]=moduleTypes[kind];
    const item={id,kind,label,owner,name,inputs:{...inputs},outputs,inventory,...extra};
    nodes.set(id,item);
    return item;
  }
  const inletCounts=new Map();
  function connect(a,b,type,input,output,delayed=false){
    const find=(ports,key)=>key||Object.keys(ports).find(k=>ports[k]===type);
    // Logical channels merge independent cables. Give every writer a named
    // inlet so that a trace can distinguish two sources on the same channel.
    if(!input&&b.kind===type+'Channel'){
      const count=(inletCounts.get(b.id)||0)+1;
      inletCounts.set(b.id,count);
      if(count>1){input='in'+count;b.inputs[input]=type}
    }
    const fromPort=find(a.outputs,output),toPort=find(b.inputs,input);
    if(a.outputs[fromPort]!==type||b.inputs[toPort]!==type)
      throw Error('Incompatible '+type+' ports on '+a.id+' → '+b.id);
    edges.push({from:a.id,to:b.id,type,fromPort,toPort,delayed});
  }
  const controls=node('keys','surface','APC keys');
  function chain(start,type,items,prefix,owner){
    const audio=type==='audio', fx=[];
    let tail=start;
    for(const {id,index,value,label} of items){
      const kind=effectKind(audio,id);
      const params=kind==='transpose'?{semitones:value??shiftValues[id]}:
        kind==='biquad'?{cutoff:value??(id===5?480:id===4?1100:1600)}:{};
      const module=node(prefix+index,kind,label,owner,{effect:id,index,params});
      connect(tail,module,type);
      for(const pin of Object.keys(params)) connect(controls,module,'parameter',pin);
      fx.push(module);
      tail=module;
    }
    return {tail,fx};
  }
  const parts=r.slots.map((s,i)=>{
    const midi=node('m:'+i,'midiChannel','MIDI '+padNumber(i),i,{limit:s.limit});
    const audio=node('a:'+i,'audioChannel','Mix '+padNumber(i),i,{level:s.volume});
    connect(controls,midi,'parameter','polyphony');
    connect(controls,audio,'parameter','level');
    const armed=recording&&i===focus;
    if(s.sequence!==false||armed){
      const seq=node('seq:'+i,'sequencer','Steps '+padNumber(i),i,{armed});
      connect(controls,seq,'command','transport');
      if(armed) connect(controls,seq,'midi','record');
      if(s.sequence!==false) connect(seq,midi,'midi');
    }
    const inserts=(start,type,offset)=>chain(start,type,range(4).map(n=>n+offset)
      .filter(n=>s.active.includes(n)).map(index=>({id:s.inserts[index],index,
        value:s.values?.[index],label:insertName(s,index)})),type+':insert:'+i+':',i);
    const pre=inserts(midi,'midi',0),post=inserts(audio,'audio',4);
    const layers=new Map();
    for(const index of s.enabled){
      const id=s.layers[index];
      if(!available(id)) continue;
      const voice=node('layer:'+i+':'+index,isMidi(id)?'midiOut':'generator',voices[id],i,{program:id,index});
      connect(pre.tail,voice,'midi');
      if(!isMidi(id)) connect(voice,audio,'audio');
      layers.set(index,voice);
    }
    return {midi,audio,pre,post,layers,sequence:s.sequence!==false};
  });
  const inputs=new Map();
  const routes=[];
  // Analyse dependencies in cable order. The closing cable gets an explicit
  // return, so every path within the current processing turn stays acyclic.
  const forward=new Map();
  function reaches(from,to,seen=new Set()){
    if(from===to) return true;
    if(seen.has(from)) return false;
    seen.add(from);
    return (forward.get(from)||[]).some(id=>reaches(id,to,seen));
  }
  function endpoint(type,key,out){
    const number=busNumber(type,key,out);
    if(number) return node(busId(number),type==='midi'?'tdmMidi':'tdmAudio',busLabel(number),null,{number});
    if(typeof key==='string'){
      const i=Number(key.slice(5));
      return out?parts[i].audio:parts[i].pre.tail;
    }
    if(type==='midi'){
      if(!out) return key?node('min:'+key,'midiIn',midiSources[key]):controls;
      return key<16?parts[key].midi:node('mout:'+key,'midiOut',ports[key-16]);
    }
    if(out) return node('aout:'+key,'audioOut',buses[key]);
    return key<16?parts[key].post.tail:node('ain:'+key,'audioIn',buses[key-16]+' in',null,{input:key});
  }
  const midi=r.follow?[{from:0,to:focus,fx:[]},...r.midi.filter(c=>c.from!==0)]:r.midi;
  for(const [type,cables] of [['midi',midi],['audio',r.audio]]) for(const route of cables){
    const {from,to,fx}=route, source=endpoint(type,from,false), sink=endpoint(type,to,true);
    const owner=source.owner??sink.owner;
    const path=chain(source,type,fx.map((id,index)=>({id,index,label:(type==='midi'?midiFx:audioFx)[id]})),
      type+':wire:'+from+'>'+to+':',owner);
    const start=source.owner===null?source.id:type+source.owner;
    const end=sink.owner===null?sink.id:type+sink.owner;
    const feedback=reaches(end,start);
    if(feedback){
      const delay=node('return:'+type+':'+from+'>'+to,type==='midi'?'midiDelay':'audioDelay',
        type==='midi'?'MIDI return':'Audio return',owner,{feedback:true});
      connect(path.tail,delay,type);
      connect(delay,sink,type,null,null,true);
    }else{
      forward.set(start,[...(forward.get(start)||[]),end]);
      connect(path.tail,sink,type);
    }
    const link={from,to,fx:path.fx,source,sink,feedback};
    routes.push(link);
    if(type==='midi'){
      if(!inputs.has(from)) inputs.set(from,[]);
      inputs.get(from).push(link);
    }
  }
  return {nodes,edges,parts,inputs,channels,routes,recording};
}
let plan=compileRack(rack,slot);
function rebuild(){plan=compileRack(rack,slot,recording)}
