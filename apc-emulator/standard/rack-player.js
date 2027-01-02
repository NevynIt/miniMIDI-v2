'use strict';
// A separate binding of the same browser audio primitives for explicitly wired
// racks. Reconcile held notes by path so a pad never retriggers other layers.
function rackPlayer(onFrame=()=>{}){
  const held=new Map(),voicesByPath=new Map(),ports=new Map(),ccValues=new Map();
  const displays=new Map(),recorded=new Set();
  let api,compiled,serial=0,audioKey='',gateOpen=new Set(),repeatTimer;
  function clearAudio(){
    for(const entry of ports.values()) for(const pin of entry.nodes) pin.disconnect();
    ports.clear();
    audioKey='';
  }
  function bindAudio(){
    if(!api||!compiled) return;
    const {gain,insert,context,output}=api;
    const key=JSON.stringify([compiled.order.map(n=>[n.id,n.kind==='generator'?'sound':n.module,n.on]),
      compiled.edges.filter(e=>e.type==='audio'&&e.on).map(e=>[e.from,e.fromPort,e.to,e.toPort])]);
    if(key===audioKey) return;
    clearAudio();audioKey=key;
    for(const n of compiled.order){
      if(![...Object.values(n.inputs),...Object.values(n.outputs)].includes('audio')) continue;
      const input=gain(1),nodes=[input],p={input,end:input,nodes};
      ports.set(n.id,p);
      if(!n.on){
        // Inline processors bypass. Sources, buses, junctions and sinks mute.
        if(!RackModel.bypass(n.kind)) input.gain.value=0;
        continue;
      }
      if(n.module==='audioMux'){
        p.end=context.createChannelMerger(2);
        p.a=gain(1);p.b=gain(1);
        p.a.connect(p.end,0,0);p.b.connect(p.end,0,1);nodes.push(p.a,p.b,p.end);
      }else if(n.module==='audioDemux'){
        const split=context.createChannelSplitter(2);
        p.a=gain(1);p.b=gain(1);
        input.connect(split);split.connect(p.a,0);split.connect(p.b,1);nodes.push(split,p.a,p.b);
      }else if(n.module==='analysis'){
        p.analyser=context.createAnalyser();
        p.analyser.fftSize=1024;p.samples=new Float32Array(p.analyser.fftSize);
        input.connect(p.analyser);nodes.push(p.analyser);
      }else if(n.module==='blend'){
        p.a=gain(.5);p.b=gain(.5);
        p.a.connect(input);p.b.connect(input);nodes.push(p.a,p.b);
      }else if(n.module==='audioDelay'){
        p.end=context.createDelay();p.end.delayTime.value=.24;
        input.gain.value=.22;input.connect(p.end);nodes.push(p.end);
      }else if(n.kind==='biquad'||n.module==='pan'){
        p.end=n.kind==='biquad'?context.createBiquadFilter():context.createStereoPanner();
        if(n.kind==='biquad') p.end.type=n.module;
        input.connect(p.end);nodes.push(p.end);
      }else if(n.definition.effect!==undefined) p.end=insert(input,n.definition,nodes);
      else if(n.module==='audioOut') input.connect(output);
    }
    for(const e of compiled.edges) if(e.on&&e.type==='audio'){
      const dest=ports.get(e.to);
      // A gain per cable keeps independent routes independent even if their
      // source and destination AudioNodes happen to be identical.
      const cable=gain(1),source=ports.get(e.from);
      source.nodes.push(cable);
      (source[e.fromPort]||source.end).connect(cable).connect(dest[e.toPort]||dest.input);
    }
    // A held oscillator keeps its input gain node across a routing change.
    for(const v of voicesByPath.values()) if(v.tap){
      v.tap.disconnect();
      if(ports.has(v.node)) v.tap.connect(ports.get(v.node).input);
    }
  }
  function adjust(){
    if(!api||!compiled) return;
    for(const n of compiled.order){
      const p=ports.get(n.id),v=n.params;
      if(!p||!n.on) continue;
      if(n.kind==='biquad'){p.end.frequency.value=v.cutoff;p.end.Q.value=v.q}
      if(n.module==='pan') p.end.pan.value=v.position/100;
      if(n.module==='blend'){p.a.gain.value=1-v.balance/100;p.b.gain.value=v.balance/100}
      if(n.module==='gate') p.input.gain.value=gateOpen.has(n.id)?1:1-v.depth/100;
      if(v.level!==undefined) p.input.gain.value=v.level/100;
    }
  }
  function reconcile(){
    if(!compiled) return;
    const wanted=new Map(),events=new Map(),now=performance.now(),captured=new Set();
    displays.clear();
    clearTimeout(repeatTimer);
    gateOpen=new Set();
    function send(n,port,event){
      for(const edge of n.outgoing){
        if(!edge.on||edge.type!=='midi'||edge.fromPort!==port) continue;
        if(!events.has(edge.to)) events.set(edge.to,[]);
        events.get(edge.to).push({...event,path:event.path+'/'+edge.id,port:edge.toPort});
      }
    }
    function interpret(n,e){
      if(n.low!==undefined&&(e.note<n.low||e.note>n.high)) return;
      if(n.display&&!compiled.edges.some(edge=>edge.to===n.id&&edge.toPort==='feedback'&&edge.on)){
        if(!displays.has(n.id)) displays.set(n.id,[]);
        displays.get(n.id).push(e);
      }
      const note=e.note+(n.params.offset||0);
      if(note>=0&&note<=127) send(n,'keys',{...e,note});
    }
    let pending=Infinity;
    for(const n of compiled.order){
      if(!n.on) continue;
      if(n.kind==='analysis'&&api&&n.outgoing.some(e=>e.on)){
        const p=ports.get(n.id);
        p.analyser.getFloatTimeDomainData(p.samples);
        let peak=0;
        for(const sample of p.samples) peak=Math.max(peak,Math.abs(sample));
        if(peak*100>=n.params.threshold){
          p.start??=now;
          send(n,'events',{path:'analysis/'+n.id,note:n.params.note,velocity:100,start:p.start});
        }else p.start=undefined;
        pending=32;
      }
      if(['surface','buttons','midiIn','sequencer'].includes(n.kind)){
        if(n.module==='sequencer'){
          const triggers=compiled.edges.filter(e=>e.to===n.id&&e.type==='command');
          if(triggers.length&&!triggers.some(e=>e.on&&compiled.nodes.get(e.from).on)) continue;
        }
        const dedicated=n.module==='apc'||n.module==='apcMk2'||
          n.kind==='surface'&&compiled.edges.some(e=>e.to===n.id&&e.toPort==='in');
        for(const e of held.values()){
          if(e.source!==undefined?n.id!==e.source:
            n.kind==='sequencer'?e.track!==n.track-1:e.track!==null||n.kind==='buttons'||dedicated) continue;
          if(n.kind==='surface') interpret(n,e);
          else send(n,n.kind==='sequencer'?'play':'out',e);
        }
      }
    }
    const later=[];
    // The delay output runs on a later pass. One repeat per path, cancelled
    // when the note is released, keeps a browser preview of a loop bounded.
    for(let pass=0;pass<2;pass++){
      if(pass){events.clear();for(const [n,e] of later) send(n,'read',e)}
      for(const n of compiled.order){
        let list=events.get(n.id)||[];
        if(n.module==='midiChannel') list=list.slice(-n.params.polyphony);
        if(n.on&&n.module==='arp'&&list.length){
          const clocks=compiled.edges.filter(e=>e.to===n.id&&e.toPort==='clock');
          if(clocks.length&&!clocks.some(e=>e.on&&compiled.nodes.get(e.from).on)) continue;
          const duration=30000/n.params.bpm,elapsed=now-Math.min(...list.map(e=>e.start));
          list.sort((a,b)=>a.note-b.note);
          const step=Math.floor(elapsed/duration);
          list=[list[step%list.length]];
          if(list[0]&&events.get(n.id).length>1) pending=Math.min(pending,duration-elapsed%duration);
        }
        for(const e of list){
          const v=n.params;
          if(!n.on){
            if(RackModel.bypass(n.kind)&&n.outputs.out==='midi') send(n,'out',e);
            if(n.module==='gate') send(n,'thru',e);
            continue;
          }
          switch(n.kind){
            case 'sequencer':
              if(v.mode===5) send(n,'play',e);
              if(e.track===null&&recording&&running&&head>=0){
                captured.add(e.path);
                if(!recorded.has(e.path)) steps.recordNote(e.note,e.velocity,n.track-1);
              }
              break;
            case 'surface':
              if(e.port==='in'){interpret(n,e);break}
              // Panel feedback is a sink, independent of the interpreted input.
            case 'leds':case 'oled':
              if(!displays.has(n.id)) displays.set(n.id,[]);
              displays.get(n.id).push(e);break;
            case 'filter':if(e.note>=v.low&&e.note<=v.high) send(n,'out',e);break;
            case 'scale':{
              const mask=v.minor?0x5ad:0xab5;
              const inScale=mask&(1<<((e.note+12-v.root)%12));
              send(n,'out',{...e,note:inScale?e.note:Math.max(0,e.note-1)});break;
            }
            case 'generator':
              if(available(n.definition.program)) wanted.set(e.path,{...e,n});
              send(n,'thru',e);break;
            case 'midiOut':wanted.set(e.path,{...e,n});break;
            case 'gate':gateOpen.add(n.id);send(n,'thru',e);break;
            case 'tdmMidi':send(n,'read',e);break;
            case 'midiDelay':
              if(!pass){
                const wait=e.start+180-now;
                if(wait<=0) later.push([n,e]);
                else pending=Math.min(wait,pending);
              }
              break;
            case 'split':send(n,e.note<v.key?'low':'high',e);break;
            case 'midiMux':
              send(n,'out',n.module==='channelMux'?{...e,channel:e.port==='a'?v.channelA:v.channelB}:e);
              break;
            case 'midiDemux':
              if(n.module==='midiDemux'||e.channel===v.channelA) send(n,'a',e);
              if(n.module==='midiDemux'||e.channel===v.channelB) send(n,'b',e);
              break;
            case 'transpose':send(n,'out',{...e,note:clamp(e.note+v.semitones,0,127)});break;
            case 'velocity':send(n,'out',{...e,velocity:clamp(Math.round(e.velocity*v.amount/100),1,127)});break;
            case 'fixed':send(n,'out',{...e,velocity:Math.min(127,v.amount)});break;
            default:send(n,'out',e);
          }
        }
      }
    }
    recorded.clear();
    for(const path of captured) recorded.add(path);
    onFrame(displays);
    if(pending<Infinity) repeatTimer=setTimeout(reconcile,Math.ceil(pending));
    for(const [key,v] of voicesByPath){
      const x=wanted.get(key);
      if(!api||!x||x.note!==v.note||x.velocity!==v.velocity||x.n.module!==v.module||x.n.id!==v.node){
        v.stop();voicesByPath.delete(key);
      }
    }
    if(!api) return;
    for(const [key,{n,note,velocity}] of wanted){
      if(voicesByPath.has(key)) continue;
      const v={node:n.id,module:n.module,note,velocity};
      if(n.module==='midiOut'){
        api.log(n.label,note,velocity);
        v.stop=()=>api.log(n.label,note,0);
      }else{
        v.tap=api.gain(1);
        v.tap.connect(ports.get(n.id).input);
        const stop=api.render(n.definition.program,note,velocity,v.tap);
        v.stop=()=>{stop();setTimeout(()=>v.tap.disconnect(),110)};
      }
      voicesByPath.set(key,v);
    }
    adjust();
  }
  function panic(){
    held.clear();recorded.clear();displays.clear();clearTimeout(repeatTimer);
    for(const v of voicesByPath.values()) v.stop();
    voicesByPath.clear();clearAudio();
  }
  function sync(){
    if(!compiled) return;
    RackModel.calculate(compiled,ccValues);
    bindAudio();reconcile();
  }
  function press(key,note,velocity,track=null,source){
    held.set(key,{path:String(++serial),note,velocity,track,source,channel:key?.channel??1,start:performance.now()});reconcile();
  }
  function release(key){if(held.delete(key)) reconcile()}
  return {
    press,release,panic,displays,
    load(plan,reset=false){
      if(reset){panic();ccValues.clear()}
      for(const id of ccValues.keys()){
        const n=plan.nodes.get(id),old=compiled?.nodes.get(id);
        if(!n||old?.module!==n.module||n.module!=='cc'&&n.kind!=='surface'||
          old.midiSource!==n.midiSource||old.cc!==n.cc||old.channel!==n.channel||old.params.cc!==n.params.cc) ccValues.delete(id);
      }
      compiled=plan;sync();
    },
    attach(next){if(!next){clearAudio();api=null;reconcile()}else{api=next;sync()}},
    cc(channel,cc,value,source){
      let matched=false;
      for(const n of compiled.order) if(n.module==='cc'&&(!n.midiSource||n.midiSource===source)&&n.cc===cc&&(!n.channel||n.channel===channel)||
          n.kind==='surface'&&n.on&&(n.params.cc??1)===cc){
        ccValues.set(n.id,value);matched=true;
      }
      if(matched) sync();
      return matched;
    },
    panel(status,code,value){
      const kind=status&240;
      for(const n of compiled.order) if(n.module==='apc'||n.module==='apcMk2'){
        if(kind===176&&code===n.params.cc&&n.on){
          ccValues.set(n.id,clamp((ccValues.get(n.id)??64)+(value>63?value-128:value),0,127));sync();
        }
        if(code>=40||![144,128].includes(kind)) continue;
        const key='panel/'+n.id+'/'+code;
        if(kind===144&&value&&n.on) press(key,code,value,null,n.id);
        else release(key);
      }
    },
    preview(id){
      const n=compiled.nodes.get(id);
      if(n.module==='audioIn'&&api) setTimeout(api.render(0,60,95,ports.get(id).input),500);
      else if(n.module==='midiIn'||n.kind==='surface'||n.kind==='buttons'){
        const key={};press(key,n.params.note??Math.min(60,n.high??127),98,null,id);setTimeout(()=>release(key),500);
      }
    },
    voices:()=>[...voicesByPath.values()].map(({node,note})=>({node,note}))
  };
}
