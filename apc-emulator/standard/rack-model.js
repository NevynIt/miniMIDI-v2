'use strict';
// A rack file describes musical choices. No DOM, AudioNodes or processor addresses.
const RackModel=(()=>{
  const types=Object.create(null), midi='midi',audio='audio',param='parameter';
  const spec=(value,min,max,step=1,unit='')=>({value,min,max,step,unit});
  const level=spec(80,0,100,1,'%'),number=value=>spec(value,-16000,16000,.01);
  const bypass=kind=>['transpose','fixed','velocity','filter','arp','scale','biquad','pan','room','echo','drive','gate'].includes(kind);
  function define(key,name,group,inputs,outputs,parameters={},extra={}){
    const ports={...inputs};
    for(const k of Object.keys(parameters)) ports[k]=param;
    const base=moduleTypes[extra.kind||key];
    types[key]={key,name,group,inputs:ports,outputs,parameters,inventory:base?.[3]||extra.inventory||'M13',...extra};
  }
  const surfaceOut=moduleTypes.surface[2];
  define('surface','Keys','Sources',moduleTypes.surface[1],surfaceOut,{},{optional:['feedback']});
  define('sequencer','Steps','Sources',moduleTypes.sequencer[1],moduleTypes.sequencer[2],
    {tempo:spec(120,30,300,1,'BPM'),length:spec(16,1,32),gate:spec(75,1,100,1,'%'),mode:spec(2,0,5)},
    {optional:['record','transport'],stateWords:1028});
  define('midiIn','MIDI input','Sources',{},{out:midi});
  define('audioIn','Audio input','Sources',{},{out:audio});
  define('midiOut','MIDI monitor','Destinations',{in:midi},{});
  define('audioOut','Audio output','Destinations',{in:audio},{});
  define('midiChannel','Logical MIDI','Routing',{in:midi},{out:midi},{polyphony:spec(4,1,8),priority:spec(0,0,2)});
  define('audioChannel','Mix','Routing',{in:audio,aux:audio},{out:audio},{level,auxLevel:level,mute:spec(0,0,1),auxMute:spec(0,0,1)},{optional:['aux']});
  for(const kind of ['tdmMidi','tdmAudio','midiDelay','audioDelay']){
    const [label,ins,outs]=moduleTypes[kind];
    define(kind,label,'Routing',ins,outs);
  }
  // Each patch compiles only its own signal path. Times are in 32-frame blocks.
  const fm=(ratio,index,attack,decay,sustain)=>({engine:'FM',ratio,index,attack,decay,sustain});
  const partials=(weights,attack,decay,sustain)=>({engine:'Additive',weights,attack,decay,sustain});
  const saw=(pulse,cutoff,sweep,attack,decay,sustain)=>({engine:'Subtractive',pulse,cutoff,sweep,attack,decay,sustain});
  const hit=(noise,bend,decay,tone=100)=>({engine:'Percussion',noise,bend,attack:1,decay,sustain:0,tone});
  // FM ratio in hundredths and peak phase excursion in 1/256 turns.
  // Subtractive patches mix pulse and saw, with a swept two-pole low pass.
  const patches={
    Felt:fm(100,29,5,1200,5), Rhodes:fm(200,68,2,1700,8), Piano:fm(301,42,2,2140,4),
    Organ:partials([95,64,43,32,0,18,0,13],3,310,96), Reed:saw(75,32,30,37,410,83),
    Glass:fm(383,91,14,2300,0), Clav:saw(55,20,190,1,380,6), Mallet:fm(400,55,1,510,0),
    'FM bell':fm(351,133,2,2660,0), Flute:partials([100,14,8,2],66,420,82),
    Brass:saw(6,43,124,39,560,71), String:saw(25,36,39,146,730,86),
    Choir:partials([92,15,51,6,46,15,5],210,550,78), Warm:saw(15,14,44,74,710,85),
    Pluck:saw(0,6,217,1,640,0), Bass:saw(62,11,45,2,410,74),
    Chime:fm(499,84,5,1730,0), Lead:saw(34,108,76,6,380,85), Pulse:saw(96,66,34,10,280,88),
    Noise:hit(100,0,2100), Square:saw(100,245,0,2,300,98),
    Round:partials([100,17,5],27,680,80), Wire:fm(605,118,2,910,16), Air:fm(705,18,174,950,76),
    Kick:hit(1,450,425,22), Snare:hit(78,55,237,79), Hat:hit(97,3,118,411),
    Tom:hit(6,71,520,45), Kit:{engine:'Percussion',kit:1}, Grain:hit(65,24,490,281),
    Dust:hit(91,5,340,219), Harp:partials([100,46,20,8,5],3,1870,0),
    Celesta:fm(398,47,3,1310,0), Tines:fm(300,85,2,1810,7),
    Chapel:partials([90,45,0,40,0,0,4,36],40,390,98), Wurli:fm(100,103,4,1550,15),
    Vox:partials([90,61,24,44,23,21],61,580,80), Tone:partials([100],4,400,100),
    Halo:fm(201,72,177,2600,69), Koto:fm(502,64,2,1145,0),
    Oboe:partials([50,95,71,51,48,13],43,450,92), Viola:saw(40,42,20,90,600,76),
    Flutes:partials([95,12,10,5,2],86,870,75), Sax:saw(85,44,55,31,280,83),
    Horn:saw(3,27,64,65,620,74), Violin:saw(19,81,35,102,870,94),
    Choirs:partials([76,38,51,30,73,4,33,8],261,790,78), Drone:fm(50,84,184,1020,91),
    Gong:fm(141,185,10,3650,0), Neon:fm(299,126,17,440,64), Growl:saw(58,8,107,8,695,78),
    Fuzz:saw(5,172,78,2,255,90), Laser:hit(0,870,330), Sub:partials([100,7],8,430,90),
    Harsh:fm(701,158,1,500,78), Orbit:fm(149,64,71,1920,70),
    Tabla:hit(7,102,360,68), Clap:hit(95,0,281,124), Shaker:hit(99,0,195,507),
    Conga:hit(4,51,590,77), Drums:{engine:'Percussion',kit:2}, Bowl:fm(277,41,31,3990,0),
    Rain:hit(89,11,1750,343), Kalimba:fm(601,51,3,1190,0)
  };
  const technique={FM:'M51',Additive:'M52',Subtractive:'M53 M55',Percussion:'M57'};
  const sounds=programs.map((name,i)=>{
    const key='sound.'+name.toLowerCase().replaceAll(' ','-');
    define(key,name,'Generators',{notes:midi},{sound:audio,thru:midi},{level:spec(100,0,100,1,'%')},
      {kind:'generator',family:'sound',program:i,patch:patches[name],
        inventory:'M49 M50 M54 '+technique[patches[name].engine]});
    return key;
  });
  for(const [id,title] of [['keys','WAV keys'],['loop','WAV loop'],['stream','WAV one-shot']]){
    define('sound.wav-'+id,title,'Generators',{notes:midi},{sound:audio,thru:midi},{level:spec(100,0,100,1,'%')},
      {kind:'generator',family:'sound',patch:{engine:'Samplers',sample:id},inventory:'SD · PCM16/24'});
  }
  define('split','Key split','MIDI',{in:midi},{low:midi,high:midi},{key:spec(60,0,127)});
  define('midiMux','MIDI merge','MIDI',{a:midi,b:midi},{out:midi});
  define('midiDemux','MIDI fan-out','MIDI',{in:midi},{a:midi,b:midi});
  const channelPair={channelA:spec(1,1,16),channelB:spec(2,1,16)};
  define('channelMux','MIDI MUX','MIDI',{a:midi,b:midi},{out:midi},channelPair,{kind:'midiMux'});
  define('channelDemux','MIDI DEMUX','MIDI',{in:midi},{a:midi,b:midi},channelPair,{kind:'midiDemux'});
  define('filter','MIDI filter','MIDI',{in:midi},{out:midi},{low:spec(36,0,127),high:spec(96,0,127)});
  define('scale','Scale','MIDI',{in:midi},{out:midi},{root:spec(0,0,11),minor:spec(0,0,1)});
  define('arp','Arpeggiator','MIDI',moduleTypes.arp[1],{out:midi},{bpm:spec(120,30,300)});
  define('transpose','Transpose','MIDI',{in:midi},{out:midi},{semitones:spec(0,-24,24,1,'st')});
  for(const [key,name] of [['velocity','Velocity'],['fixed','Fixed velocity']])
    define(key,name,'MIDI',{in:midi},{out:midi},{amount:spec(100,1,200)}, {family:'velocity',inventory:'M18'});
  define('gate','MIDI gate','Mixed',{notes:midi,signal:audio},{thru:midi,sound:audio},
    {depth:spec(100,0,100,1,'%')},{inventory:'M16 M22'});
  define('blend','Crossfade','Audio',{a:audio,b:audio},{out:audio},{balance:spec(50,0,100,1,'%')},{inventory:'M20 M22'});
  define('analysis','Sound analysis','Mixed',{in:audio},{events:midi},{threshold:spec(10,1,100,1,'%'),note:spec(60,0,127),spectrum:spec(0,0,1),release:spec(60,0,500,1,'ms')});
  for(const key of ['audioMux','audioDemux']) define(key,moduleTypes[key][0],'Audio',moduleTypes[key][1],moduleTypes[key][2]);
  define('fork','Audio fan-out','Audio',{in:audio},{a:audio,b:audio},{},{inventory:'M20'});
  for(const [key,name] of [['lowpass','Low pass'],['highpass','High pass'],['bandpass','Band pass']])
    define(key,name,'Audio',{in:audio},{out:audio},{cutoff:spec(1600,60,16000,1,'Hz'),q:spec(1,.1,18,.1)},
      {kind:'biquad',family:'filter'});
  define('pan','Pan','Audio',{in:audio},{out:audio},{position:spec(0,-100,100)});
  for(const [key,name,id] of [['drive','Drive',1],['echo','Echo',2],['room','Room',3]])
    define(key,name,'Audio',{in:audio},{out:audio},{
      mix:spec(id===1?100:35,0,100,1,'%'),amount:spec(id===1?25:55,0,95,1,'%'),time:spec(180,1,500,1,'ms')},
      {stateWords:[0,64,4100,3008][id],family:'colour',effect:id,inventory:['','M64','M60','M61'][id]});
  // An interpreter consumes normalized controller events. Feedback never feeds keys.
  for(const [key,name,inventory,cc,low,high] of [
    ['apc','APC Key 25','M39 H49',48,0,39],['apcMk2','APC Key 25 mk2','M39 H49',48,0,39],
    ['launchpad','Launchpad grid','M39',1,0,63],['p85','P85 Wrap / MIDI piano','M40 H50',64,21,108],
    ['webSurface','Web / PC / mobile','M44 H51',1,0,127],['lcd','LCD HAT','M45 H44 H46',1,0,127]
  ]) define(key,name,'Surfaces',{in:midi,feedback:midi},surfaceOut,
    {cc:spec(cc,0,119),offset:spec(0,-48,48,1,'st')},
    {kind:'surface',inventory,optional:['in','feedback'],low,high,display:key==='lcd'?'LCD HAT':'Feedback',
      frameBytes:key==='lcd'?240*2:0});
  // These devices speak regular channel MIDI. The channel and the selected
  // CC belong to the rack. Browser port identifiers never enter a project.
  for(const [key,name,cc] of [
    ['mpkMini3','Akai MPK mini mk3',1],['midiKeys','Generic USB MIDI',1],['pads8','8 velocity pads + 8 knobs',1],
    ['microFreak','Arturia MicroFreak',23],['circuitTracks','Novation Circuit Tracks',1]
  ]) define(key,name,'Surfaces',{in:midi,feedback:midi},surfaceOut,
    {cc:spec(cc,0,119),offset:spec(0,-48,48,1,'st'),channel:spec(0,0,16)},
    {kind:'surface',inventory:'M40',optional:['in','feedback'],low:0,high:127,
     display:'Feedback',usbMidi:true});
  for(const [key,name,inventory] of [
    ['buttons','Button UI / HID','M41 M43 H41'],['encoder','Panel encoder','M41 H42'],
    ['hid','HID / XY controller','M43 H30 H31 H32 H33 H34']
  ]) define(key,name,'Surfaces',{}, {out:midi,action:'command',value:param},
    {note:spec(60,0,127),control:spec(64,0,127)}, {kind:'buttons',inventory});
  for(const [key,name,inventory,pixels] of [
    ['leds','LED UI · 8×8 matrix','M42 M47 H47',64],['keyLights','Key Lights','M42 H47',88],
    ['ledStrip','LED strip','M47 H47',32],['statusLed','Status LED','M47 H48',1]
  ]) define(key,name,'Displays & lights',{in:midi},{},{first:spec(key==='keyLights'?21:36,0,127),brightness:level},
    {kind:'leds',inventory,pixels,display:name,frameBytes:pixels*3});
  define('oled','OLED · text and status','Displays & lights',{in:midi},{},{value:spec(0,0,127)},
    {inventory:'M46 H45',display:'OLED',optional:['in'],frameBytes:128*64/8});
  define('cc','MIDI CC','Parameters',{}, {value:param},{},{inventory:'M18 M25 M48'});
  for(const [key,name,op] of [
    ['add','Add',(a,b)=>a+b],['subtract','Subtract',(a,b)=>a-b],['multiply','Multiply',(a,b)=>a*b],
    ['min','Minimum',Math.min],['max','Maximum',Math.max]
  ]) define(key,name,'Parameters',{}, {value:param},{a:number(0),b:number(key==='multiply'?1:0)},
    {family:'math',op,inventory:'M25 M27'});
  function check(ok,why){if(!ok) throw Error(why)}
  const byId=(r,id)=>r.nodes.find(n=>n.id===id)||r.cables.find(e=>e.id===id);
  function next(r,prefix){
    let i=1;
    while(byId(r,prefix+i)) i++;
    return prefix+i;
  }
  function blank(name='New rack'){
    return {format:'miniMIDI.rack',version:1,name,nodes:[],cables:[],pages:[{name:'Play',controls:[]}]};
  }
  function add(r,key,label=''){
    const t=types[key],values={};
    for(const [pin,p] of Object.entries(t.parameters)) values[pin]=p.value;
    const n={id:next(r,'n'),module:key,label,on:true,switchable:false,choices:[key],values};
    if(key==='cc') Object.assign(n,{cc:1,channel:0,min:0,max:127});
    if(key==='sequencer') n.track=1;
    if(key==='tdmMidi'||key==='tdmAudio')
      n.bus=range(32).map(i=>i+1).find(i=>!r.nodes.some(v=>v.bus===i))||1;
    r.nodes.push(n);
    return n;
  }
  function wire(r,from,out,to,input){
    const cable={id:next(r,'c'),from,out,to,in:input,on:true,switchable:false};
    r.cables.push(cable);
    return cable;
  }
  const label=n=>n.label||(n.bus?busLabel(n.bus):types[n.module].name);
  const title=(r,id)=>{
    const n=byId(r,id);
    if(!n) return 'Missing';
    return n.module?label(n):label(byId(r,n.from))+' → '+label(byId(r,n.to));
  };
  function bind(r,target,action,position,extra={}){
    const binding={target,action,position,...extra};
    r.controls.push(binding);
    return binding;
  }
  const inRange=(x,a,b)=>Number.isInteger(x)&&x>=a&&x<=b;
  const text=(x,max)=>typeof x==='string'&&x.length<=max;
  function fields(obj,list){
    check(obj&&typeof obj==='object'&&!Array.isArray(obj)&&Object.keys(obj).every(k=>list.includes(k)),
      'Unexpected field in the rack file.');
  }
  function compile(r){
    fields(r,['format','version','name','nodes','cables','pages']);
    check(r?.format==='miniMIDI.rack'&&r.version===1&&text(r.name,64)&&r.name.trim(),'Expected a miniMIDI rack, version 1.');
    check(Array.isArray(r.nodes)&&Array.isArray(r.cables)&&Array.isArray(r.pages)&&r.pages.length,'Missing modules, cables or pages.');
    const nodes=new Map(),edges=[],targets=new Map(),ids=new Set(),buses=new Set(),pairs=new Set();
    function unique(n){
      check(text(n.id,60)&&/^[A-Za-z][A-Za-z0-9_-]*$/.test(n.id)&&!ids.has(n.id),'Invalid or duplicate ID.');
      check(typeof n.switchable==='boolean'&&typeof n.on==='boolean'&&(n.on||n.switchable),'A fixed item must be on.');
      ids.add(n.id);
    }
    for(const n of r.nodes){
      fields(n,['id','module','values','ranges','label','switchable','on','choices','layerList','sample','cc','channel','min','max','midiSource','liveTarget','bus','track']);
      unique(n);
      const t=types[n.module];
      check(typeof n.module==='string'&&t&&text(n.label,40),'Unknown module or invalid label on '+n.id);
      if(n.sample!==undefined){
        fields(n.sample,['path','root','kib']);
        const {path,root,kib}=n.sample;
        check(t.kind==='generator'&&typeof path==='string'&&path.trim().length&&
          new TextEncoder().encode(path).length<=255&&!/[\\:\x00-\x1f]/.test(path)&&!path.includes('..')&&/\.wav$/i.test(path)&&
          Number.isInteger(root)&&root>=0&&root<=127&&Number.isInteger(kib)&&kib>=4&&kib<=255,'Choose a valid SD WAV path, root key and sample memory for '+n.id+'.');
      }
      if(n.layerList!==undefined)check(typeof n.layerList==='boolean'&&t.kind==='generator','Invalid layer list.');
      check(Array.isArray(n.choices)&&n.choices.includes(n.module)&&n.choices.length===new Set(n.choices).size&&
        n.choices.every(k=>typeof k==='string'&&(k===n.module||t.family&&types[k]?.family===t.family)),'Incompatible alternatives on '+n.id);
      // Fill the added controls when opening a pre-R590 rack. Preserve unknown-field checks.
      const legacy={sequencer:[],midiChannel:['polyphony'],audioChannel:['level'],analysis:['threshold','note'],room:[],echo:[],drive:[]}[n.module];
      if(legacy&&n.values&&Object.getPrototypeOf(n.values)!==null&&typeof n.values==='object'&&!Array.isArray(n.values)
        &&Object.keys(n.values).length===legacy.length&&legacy.every(k=>Object.hasOwn(n.values,k))){
        for(const [k,p] of Object.entries(t.parameters)) if(!Object.hasOwn(n.values,k))n.values[k]=p.value;
      }
      check(n.values&&typeof n.values==='object'&&!Array.isArray(n.values)&&Object.keys(n.values).length===Object.keys(t.parameters).length,'Invalid parameters on '+n.id);
      const parameters={...t.parameters};
      if(n.ranges!==undefined){
        fields(n.ranges,Object.keys(t.parameters));
        for(const [k,bounds] of Object.entries(n.ranges)){
          const p=parameters[k];
          check(Array.isArray(bounds)&&bounds.length===2&&bounds.every(Number.isFinite)&&
            bounds[0]>=p.min&&bounds[1]<=p.max&&bounds[0]<=bounds[1]&&
            (p.step!==1||bounds.every(Number.isInteger)),'Invalid range for '+k+' on '+n.id);
          parameters[k]={...p,min:bounds[0],max:bounds[1]};
        }
      }
      for(const [k,p] of Object.entries(parameters))
        check(Number.isFinite(n.values[k])&&n.values[k]>=p.min&&n.values[k]<=p.max&&(p.step!==1||Number.isInteger(n.values[k])),
          'Keep '+k+' within its range on '+n.id+'.');
      if(n.module==='cc') check(inRange(n.cc,0,119)&&inRange(n.channel,0,16)&&[n.min,n.max].every(x=>Number.isFinite(x)&&Math.abs(x)<=16000),'Check the CC number, channel or range.');
      else check(['cc','channel','min','max','midiSource','liveTarget'].every(key=>n[key]===undefined),'Only a CC input can have a MIDI controller range.');
      if(n.module==='sequencer') check(inRange(n.track,1,16),'Steps use tracks 1 to 16.');
      else check(n.track===undefined,'Only a sequencer can select a track.');
      if(n.module==='tdmAudio'||n.module==='tdmMidi'){
        check(inRange(n.bus,1,32)&&!buses.has(n.bus),'Use the existing TDM channel or choose a free number.');
        buses.add(n.bus);
      }else check(n.bus===undefined,'Only a TDM channel can own a bus.');
      nodes.set(n.id,{...t,...n,label:label(n),definition:{...t,parameters},inputs:t.inputs,outputs:t.outputs,
        kind:t.kind||n.module,outgoing:[],pending:0,params:{...n.values}});
    }
    for(const n of nodes.values()) if(n.module==='cc'){
      if(n.midiSource!==undefined){
        const source=nodes.get(n.midiSource);
        check(source&&(source.kind==='surface'||source.module==='midiIn'),'Choose an existing MIDI input for '+n.id+'.');
      }
      if(n.liveTarget!==undefined){
        const target=nodes.get(n.liveTarget);
        check(target?.switchable&&((target.kind==='generator'&&(target.choices.length>1||target.layerList))||
          ['biquad','pan','room','echo','drive'].includes(target.kind)),'Choose a switchable register or insert for '+n.id+'.');
      }
    }
    for(const c of r.cables){
      fields(c,['id','from','out','to','in','on','switchable']);
      unique(c);
      const a=nodes.get(c.from),b=nodes.get(c.to);
      check(a&&b&&typeof c.out==='string'&&typeof c.in==='string'&&Object.hasOwn(a.outputs,c.out)&&
        Object.hasOwn(b.inputs,c.in)&&a.outputs[c.out]===b.inputs[c.in],'Connect an output to a matching input.');
      const type=a.outputs[c.out], key=c.to+'.'+c.in;
      const pair=c.from+'.'+c.out+'>'+key;
      check(!pairs.has(pair),'This cable already exists.');
      pairs.add(pair);
      if(type==='parameter'||b.bus||['blend','midiMux','audioMux'].includes(b.kind)){
        check(!targets.has(key),b.bus?'One writer per TDM channel.':b.label+' · '+c.in+' already has a source.');
        targets.set(key,c);
      }
      const delayed=['midiDelay','audioDelay'].includes(a.module);
      const edge={id:c.id,from:c.from,to:c.to,fromPort:c.out,toPort:c.in,type,delayed,on:c.on,switchable:c.switchable};
      edges.push(edge);
      a.outgoing.push(edge);
      if(!delayed) b.pending++;
    }
    // Include every optional path. A single order works for every combination.
    const order=[...nodes.values()].filter(n=>!n.pending);
    for(const n of order) for(const e of n.outgoing){
      const b=nodes.get(e.to);
      if(!e.delayed&&!--b.pending) order.push(b);
    }
    check(order.length===nodes.size,'Feedback needs a delay line. Parameter cycles cannot run.');
    const pageNames=new Set();
    for(const page of r.pages){
      fields(page,['name','controls']);
      check(text(page.name,32)&&page.name.trim()&&!pageNames.has(page.name)&&Array.isArray(page.controls),'Choose a unique page name.');
      pageNames.add(page.name);
      const slots=new Set();
      for(const b of page.controls){
        fields(b,['action','target','position','choice','pin','value','label']);
        check(typeof b.action==='string'&&typeof b.target==='string'&&
          (b.pin===undefined||typeof b.pin==='string')&&(b.choice===undefined||typeof b.choice==='string')&&
          (b.value===undefined||Number.isFinite(b.value)),'Invalid action or value on '+page.name);
        const n=byId(r,b.target),knob=b.action==='knob';
        const k=(knob?'k':'p')+b.position;
        check(n&&inRange(b.position,1,knob?8:40)&&!slots.has(k)&&text(b.label??'',20),'Missing or duplicate page control.');
        slots.add(k);
        const p=nodes.get(b.target)?.definition.parameters[b.pin];
        check(b.action==='toggle'&&n.switchable||b.action==='select'&&n.choices?.length>1&&n.choices.includes(b.choice)||
          p&&Object.hasOwn(nodes.get(b.target).definition.parameters,b.pin)&&(knob||b.action==='set'&&
            Number.isFinite(b.value)&&b.value>=p.min&&b.value<=p.max&&(p.step!==1||Number.isInteger(b.value))),
            'Check the control or parameter limits on '+page.name+'.');
      }
    }
    return {nodes,edges,order,targets};
  }
  function calculate(plan,ccValues){
    for(const n of plan.order){
      n.params={...n.values};
      for(const [key,p] of Object.entries(n.definition.parameters)){
        const link=plan.targets.get(n.id+'.'+key);
        const source=link?.on&&plan.nodes.get(link.from);
        const v=source?.on&&Number.isFinite(source.result)?source.result:n.values[key];
        n.params[key]=+clamp(Math.round(v/p.step)*p.step,p.min,p.max).toFixed(3);
      }
      const {a,b}=n.params;
      if(n.module==='cc'){
        const v=ccValues.get(n.id);
        n.result=v==null?undefined:n.min+v/127*(n.max-n.min);
      }else if(n.kind==='surface') n.result=ccValues.get(n.id);
      else if(n.kind==='buttons') n.result=n.params.control;
      else if(n.definition.op) n.result=clamp(n.definition.op(a,b),-16000,16000);
    }
  }
  function capture(graph){
    const r=blank('My instrument'),refs=new Map();
    for(const m of graph.nodes){
      let key=m.kind;
      if(m.kind==='generator') key=sounds[m.program];
      if(key==='biquad') key=m.effect===4?'highpass':'lowpass';
      if(key==='audioDelay'&&!m.feedback) key='echo';
      if(key==='velocity'&&m.effect===7) key='fixed';
      const n=add(r,key,key.startsWith('sound.')||m.number?'':m.label);
      if(m.kind==='sequencer') n.track=m.owner+1;
      if(m.kind==='midiChannel') n.values.polyphony=m.limit;
      if(m.kind==='audioChannel') n.values.level=Math.round(m.level*100);
      if(m.kind==='pan') n.values.position=m.effect===6?-78:78;
      if(m.kind==='velocity') n.values.amount=m.effect===7?96:m.effect===3?50:200;
      if(m.number) n.bus=m.number;
      Object.assign(n.values,m.params);
      if(m.program!==undefined||m.effect!==undefined) n.switchable=true;
      refs.set(m.id,n);
    }
    for(const e of graph.edges){
      const a=refs.get(e.from),b=refs.get(e.to);
      wire(r,a.id,a.module==='echo'?'out':e.fromPort,b.id,b.module==='echo'||/^in\d+$/.test(e.toPort)?'in':e.toPort);
    }
    const keys=r.nodes.find(n=>n.module==='surface');
    if(keys) for(const n of r.nodes) if(n.module==='sequencer') wire(r,keys.id,'action',n.id,'transport');
    r.nodes.filter(n=>n.switchable).slice(0,40).forEach((n,i)=>bind(r.pages[0],n.id,'toggle',i+1));
    return r;
  }
  function example(){
    const r=blank('Split keys'),p=r.pages[0];
    const keys=add(r,'surface'),split=add(r,'split'),bass=add(r,'sound.bass'),piano=add(r,'sound.piano');
    const gate=add(r,'gate'),mix=add(r,'blend'),lpf=add(r,'lowpass'),out=add(r,'audioOut','Codec');
    const cc=add(r,'cc'),math=add(r,'multiply');
    split.values.key=64;cc.cc=74;cc.min=200;cc.max=7000;math.values.a=3600;math.values.b=.65;
    piano.choices.push('sound.flute','sound.chime','sound.fm-bell');
    lpf.choices.push('highpass','bandpass');
    piano.switchable=lpf.switchable=true;
    wire(r,keys.id,'keys',split.id,'in');
    wire(r,split.id,'low',bass.id,'notes');wire(r,split.id,'high',piano.id,'notes');
    wire(r,bass.id,'sound',mix.id,'a');
    wire(r,piano.id,'sound',gate.id,'signal');wire(r,split.id,'high',gate.id,'notes');
    const high=wire(r,gate.id,'sound',mix.id,'b');high.switchable=true;
    wire(r,mix.id,'out',lpf.id,'in');wire(r,lpf.id,'out',out.id,'in');
    wire(r,cc.id,'value',math.id,'a');wire(r,math.id,'value',lpf.id,'cutoff');
    bind(p,piano.id,'toggle',1,{label:'Upper'});
    bind(p,lpf.id,'toggle',2,{label:'Filter'});
    bind(p,high.id,'toggle',3,{label:'Send B'});
    piano.choices.forEach((choice,i)=>bind(p,piano.id,'select',9+i,{choice}));
    [0,25,50,75,100].forEach((value,i)=>bind(p,mix.id,'set',17+i,{pin:'balance',value,label:value+'% B'}));
    bind(p,mix.id,'knob',1,{pin:'balance'});
    bind(p,math.id,'knob',2,{pin:'b'});
    const q={name:'Tone',controls:[]};r.pages.push(q);
    lpf.choices.forEach((choice,i)=>bind(q,lpf.id,'select',1+i,{choice}));
    [.25,.5,1,1.5,2].forEach((value,i)=>bind(q,math.id,'set',9+i,{pin:'b',value,label:'×'+value}));
    bind(q,lpf.id,'knob',1,{pin:'q'});
    return r;
  }
  function panels(){
    const r=blank('Panel monitor');
    const keys=add(r,'p85'),pads=add(r,'apcMk2'),channel=add(r,'midiChannel');
    const scale=add(r,'scale'),arp=add(r,'arp'),sound=add(r,'sound.piano');
    const leds=add(r,'leds'),oled=add(r,'oled'),lights=add(r,'keyLights');
    const out=add(r,'audioOut','Codec');
    pads.values.offset=36;
    sound.choices.push('sound.flute','sound.fm-bell');
    scale.switchable=arp.switchable=true;
    scale.on=arp.on=false;
    wire(r,keys.id,'keys',channel.id,'in');
    wire(r,pads.id,'keys',channel.id,'in');
    wire(r,channel.id,'out',lights.id,'in');
    wire(r,channel.id,'out',scale.id,'in');
    wire(r,scale.id,'out',arp.id,'notes');
    wire(r,arp.id,'out',leds.id,'in');
    wire(r,arp.id,'out',oled.id,'in');
    wire(r,pads.id,'value',oled.id,'value');
    wire(r,arp.id,'out',sound.id,'notes');
    wire(r,sound.id,'sound',out.id,'in');
    bind(r.pages[0],arp.id,'knob',2,{pin:'bpm',label:'Arp tempo'});
    return r;
  }
  return {types,compile,calculate,blank,capture,example,panels,add,wire,bind,label,title,byId,check,bypass};
})();
