'use strict';
// Musical ownership is independent of audio output. A late release can only
// close the groups created by that press, even after stealing or changing focus.
const engine = (() => {
  const groups = range(16).map(()=>[]);
  const inputs = new Map(), midiLog = [], sampleCache = new Map();
  let context, output, mix=[], chains=[], enabled=false, sampleNoise=1, graphPlayer;
  function noise(){
    sampleNoise=(1664525*sampleNoise+1013904223)>>>0;
    return sampleNoise/2147483648-1;
  }
  function log(port,note,velocity){
    midiLog.unshift({port,note,velocity});
    midiLog.length=Math.min(6,midiLog.length);
  }
  function gain(n){
    const g=context.createGain();
    g.gain.value=n;
    return g;
  }
  function insert(start,module,nodes){
    const id=module.effect;
    let fx;
    if(id===1){
      fx=context.createWaveShaper();
      fx.curve=Float32Array.from(range(257),i=>Math.tanh((i/128-1)*3)*.65);
    }else if(id===2 || id===3){
      fx=gain(.8);
      const delay=context.createDelay(), wet=gain(id===2?.37:.55);
      delay.delayTime.value=id===2?.28:.048;
      start.connect(delay).connect(wet).connect(delay);
      wet.connect(fx); nodes.push(delay,wet);
    }else if(id>=6){
      fx=context.createStereoPanner();
      fx.pan.value=id===6?-.78:.78;
    }else{
      fx=context.createBiquadFilter();
      fx.type=id===4?'highpass':'lowpass';
      fx.frequency.value=module.params.cutoff;
    }
    start.connect(fx); nodes.push(fx);
    return fx;
  }
  // Keep the oscillator destinations alive across edits. Bind each audio
  // node once, then use the very same directed edges as the routing view.
  function connectBus(){
    if(!context) return;
    for(const node of chains) node.disconnect();
    chains=[];
    if(graphPlayer){
      graphPlayer.attach(enabled?{context,output,gain,insert,render,log}:null);
      return;
    }
    if(!enabled) return;
    const bound=new Map();
    function bind(id){
      if(bound.has(id)) return bound.get(id);
      const m=plan.nodes.get(id);
      const input=m.kind==='audioChannel'?mix[m.owner]:m.kind==='audioIn'?mix[m.input]:
        m.kind==='tdmAudio'&&m.number<=4?mix[18+m.number]:gain(1);
      chains.push(input);
      let end=input;
      if(m.kind==='audioChannel') input.gain.value=m.level;
      if(m.kind==='audioIn') input.gain.value=.62;
      if(m.effect!==undefined) end=insert(input,m,chains);
      if(m.feedback){
        input.gain.value=.22;
        end=context.createDelay();
        end.delayTime.value=.24;
        input.connect(end);chains.push(end);
      }
      if(m.kind==='audioOut') end.connect(output);
      const pair={input,end};
      bound.set(id,pair);
      return pair;
    }
    for(const edge of plan.edges){
      if(edge.type!=='audio'||plan.nodes.get(edge.from).kind==='generator') continue;
      bind(edge.from).end.connect(bind(edge.to).input);
    }
  }
  // The worklet runs one stock generator per held key. Each instance has its
  // own zeroed memory and DSP state. The rack still owns note limits and routing.
  function registerVoice(){
    class RackVoice extends AudioWorkletProcessor {
      constructor({processorOptions:{module,note,velocity}}){
        super();
        const {memory,__heap_base,rack_process}=new WebAssembly.Instance(module).exports;
        const ptr=__heap_base.value,a=ptr+36,b=a+196,out=b+196,thru=out+196;
        new Int32Array(memory.buffer,ptr,9).set([a,b,out,thru,100*1024,0,0,0,thru+196]);
        this.keys=new Uint8Array(memory.buffer,a+64,128);
        this.keys[note]=velocity;
        this.processBlock=rack_process;
        this.ptr=ptr;
        this.pcm=new Int16Array(memory.buffer,out,32);
        this.cursor=32;
        this.tail=-1;
        this.port.onmessage=()=>{
          this.keys[note]=0;
          this.tail=32*102;
        };
      }
      process(_,outputs){
        const dst=outputs[0][0];
        for(let i=0;i<dst.length;++i){
          if(this.cursor===32){this.processBlock(this.ptr);this.cursor=0}
          dst[i]=this.pcm[this.cursor++]*(.48/32768);
          if(this.tail>0&&!--this.tail)return false;
        }
        return true;
      }
    }
    registerProcessor('minimidi-rack-voice',RackVoice);
  }
  let voicesReady=false;
  const modules=new Map();
  async function prepareVoices(){
    if(!context.audioWorklet||context.sampleRate!==48000||typeof RackVoices==='undefined')return;
    const url=URL.createObjectURL(new Blob(['('+registerVoice.toString()+')()'],{type:'text/javascript'}));
    try{
      await context.audioWorklet.addModule(url);
      await Promise.all(programs.map(async(name,i)=>{
        const bytes=Uint8Array.from(atob(RackVoices['sound.'+name.toLowerCase().replaceAll(' ','-')]),ch=>ch.charCodeAt(0));
        modules.set(i,await WebAssembly.compile(bytes));
      }));
      voicesReady=true;
    }finally{URL.revokeObjectURL(url)}
  }
  function compiledVoice(id,note,velocity,bus){
    const player=new AudioWorkletNode(context,'minimidi-rack-voice',{
      numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[1],
      processorOptions:{module:modules.get(id),note,velocity}
    });
    player.connect(bus);
    return ()=>{
      player.port.postMessage('release');
      setTimeout(()=>{player.disconnect();player.port.close()},180);
    };
  }
  function enable(value){
    if(value && !context){
      try{context=new AudioContext({sampleRate:48000})}catch{context=new AudioContext()}
      prepareVoices().catch(e=>console.warn('Using Web Audio synthesis',e));
      output=gain(.55); output.connect(context.destination);
      mix=range(16+buses.length).map(()=>gain(1));
    }
    if(value) context.resume();
    enabled=value;
    if(context) {
      output.gain.value=enabled?.55:0;
      connectBus();
    }
    for(const list of groups) for(const g of list) refresh(g);
  }
  // Build small original percussion/sample buffers locally. No network or SD.
  function sample(id,note){
    const kind=isKit(id)?note%4:id%8;
    const key=id*10+kind;
    if(!sampleCache.has(key)){
      const buffer=context.createBuffer(1,Math.floor(context.sampleRate*.78),context.sampleRate);
      const data=buffer.getChannelData(0);
      for(let i=0;i<data.length;i++){
        const t=i/context.sampleRate;
        const tone=Math.sin(2*Math.PI*t*(kind<4?55+kind*45+110*Math.exp(-t*22):261.63));
        const grit=kind===2||kind===1?.83:kind===6?.54:.06;
        data[i]=((1-grit)*tone+grit*noise()+.14*Math.sin(2*Math.PI*t*(523+id)))*Math.exp(-t*(kind===2?32:kind>3?5:12));
      }
      sampleCache.set(key,buffer);
    }
    return sampleCache.get(key);
  }
  function render(id,note,velocity,bus){
    if(voicesReady&&modules.has(id))return compiledVoice(id,note,velocity,bus);
    // Fallback during startup and on browsers without 48 kHz audio worklets.
    const t=context.currentTime, f=440*2**((note-69)/12);
    const amp=gain(0), peak=velocity/127*.12;
    const oscillators=[];
    let decay=false;
    if(family(id)===3){
      const player=context.createBufferSource();
      player.buffer=sample(id,note);
      if(!isKit(id)) player.playbackRate.value=2**((note-60)/12);
      player.connect(amp); oscillators.push(player);
    }else{
      const k=id%8, familyID=family(id);
      const osc=context.createOscillator();
      osc.type=['sine','triangle','sine','sine','triangle','sine','triangle','triangle'][k];
      osc.frequency.value=f*(k===7 && familyID!==0?.5:1);
      const add=context.createOscillator(), amount=gain(.18);
      add.frequency.value=f*[2,3,2,1.5,2,1.002,4,2.01][k]*(id>=32?1.005:1);
      if(familyID===1 || k===1){
        amount.gain.value=f*(k===0?1.6:.3);
        amount.gain.exponentialRampToValueAtTime(.01,t+.3+k*.25);
        add.connect(amount).connect(osc.frequency);
      }else{
        if(familyID===2) osc.type=['sine','sawtooth','square','triangle'][k%4];
        if(id===11 || id===43) osc.type='triangle';
        add.connect(amount).connect(amp);
      }
      oscillators.push(osc,add);
      osc.connect(amp);
      decay=[0,1,2,5,6,7,8,14,16,22].includes(id%32);
    }
    amp.connect(bus);
    amp.gain.linearRampToValueAtTime(peak,t+(id%32===11?.09:.012));
    if(decay) amp.gain.exponentialRampToValueAtTime(.001,t+1.6);
    oscillators.forEach(o=>o.start(t));
    return ()=>{
      const now=context.currentTime;
      amp.gain.cancelScheduledValues(now);
      amp.gain.setTargetAtTime(0,now,.016);
      oscillators.forEach(o=>o.stop(now+.09));
    };
  }
  function refresh(g){
    const s=plan.parts[g.slot];
    const event=transform(g.note,g.velocity,s.pre.fx);
    // Keep unrelated layers sounding. A toggle adds or releases just one branch.
    for(const [index,member] of g.members){
      const id=s.layers.get(index)?.program;
      if(id!==member.id ||
         member.note!==event.note || member.velocity!==event.velocity || (!enabled&&!isMidi(id))){
        member.stop(); g.members.delete(index);
      }
    }
    for(const [index,{program:id}] of s.layers){
      if(g.members.has(index)) continue;
      const {note,velocity}=event;
      if(isMidi(id)){
        log(voices[id],note,velocity);
        g.members.set(index,{id,note,velocity,stop:()=>log(voices[id],note,0)});
      }else if(enabled){
        g.members.set(index,{id,note,velocity,stop:render(id,note,velocity,mix[g.slot])});
      }
    }
  }
  function remove(g){
    const list=groups[g.slot], i=list.indexOf(g);
    if(i===-1) return;
    list.splice(i,1);
    for(const member of g.members.values()) member.stop();
    g.members.clear();
  }
  function voicesAt(i){
    const list=groups[i];
    while(list.length>plan.parts[i].midi.limit) remove(list[0]);
    for(const g of list) refresh(g);
  }
  function update(i,reroute=false){
    rebuild();
    voicesAt(i);
    if(reroute) connectBus();
    if(mix[i]) mix[i].gain.value=plan.parts[i].audio.level;
  }
  function release(key){
    if(graphPlayer) return graphPlayer.release(key);
    for(const stop of inputs.get(key)||[]) stop();
    inputs.delete(key);
  }
  function press(key,n,v=100,from=0,direct=null){
    if(graphPlayer) return graphPlayer.press(key,n,v,direct);
    release(key);
    const offs=[];
    // Share one incoming event across all readers of a TDM channel. Keep
    // every release with its original press, even if a cable moves later.
    const atPress=plan;
    function dispatch(source,event,returned=false){
      for(const path of atPress.inputs.get(source)||[]){
        const hit=transform(event.note,event.velocity,path.fx);
        if(path.feedback){
          if(returned) continue;
          // One delayed repeat per branch in the browser audition.
          const handle=setTimeout(()=>{
            const active=plan.inputs.get(source)?.some(r=>r.to===path.to&&r.feedback);
            if(active) deliver(path.to,hit,true);
          },180);
          offs.push(()=>clearTimeout(handle));
        }else deliver(path.to,hit,returned);
      }
    }
    function deliver(to,{note,velocity},returned){
      if(typeof to==='string') dispatch(to,{note,velocity},returned);
      else if(to>=16){
        const port=ports[to-16];
        log(port,note,velocity); offs.push(()=>log(port,note,0));
      }else{
        const g={slot:to,note,velocity,members:new Map()};
        groups[to].push(g); voicesAt(to); offs.push(()=>remove(g));
        dispatch(local(to),transform(note,velocity,atPress.parts[to].pre.fx),returned);
      }
    }
    if(direct===null) dispatch(from,{note:n,velocity:v});
    else deliver(direct,{note:n,velocity:v},false);
    inputs.set(key,offs);
  }
  function panic(){
    graphPlayer?.panic();
    for(const key of [...inputs.keys()]) release(key);
    connectBus();
  }
  function ping(i){
    if(!enabled) return;
    if(!mix[i]) return;
    const stop=render(1,60,100,mix[i]);
    setTimeout(stop,600);
  }
  return {groups,midiLog,enable,update,press,release,panic,ping,connectBus,
    useGraph(player){
      graphPlayer?.attach(null);
      graphPlayer=player;
      connectBus();
    },
    wake:()=>{if(enabled&&context.state==='suspended') context.resume()},
    sounding:()=>enabled,compiledVoices:()=>voicesReady};
})();
