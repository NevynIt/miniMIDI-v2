// R12's bounded stereo pump, shared by touch and MIDI. The player reads the
// original files on demand. A program change retires even an in-flight read.
const $=id=>document.getElementById(id);
export function createKeys({unlock,stopAudio,selection,voice,status}){
  const grid=$('sampleKeys'),panel=$('keyboard'),level=$('sampleVelocity');
  const held=new Map(),nodes=new Set();
  let session=0,loading,active,base=48,bank,program,access,input;
  function paint(){
    const keys=new Set(held.values());
    for(const button of grid.children)button.setAttribute('aria-pressed',String(keys.has(+button.value)));
  }
  function stop(){
    ++session;
    active?.out.disconnect();
    loading=active=null;
    for(const n of nodes)n.stop();
    nodes.clear();held.clear();
    paint();
    $('keyStatus').textContent='';
  }
  function fail(e){
    stop();
    status(e.message||String(e),'error');
  }
  async function pump(token,{audio,out,vm,pending}){
    let next=audio.currentTime;
    while(session===token&&(vm.active()||pending.length)){
      if(next>audio.currentTime+.033){
        await new Promise(resolve=>setTimeout(resolve,6));
        continue;
      }
      const buf=audio.createBuffer(2,512,48000);
      for(let offset=0;offset<512;offset+=64){
        // A MIDI event cannot invalidate a pending request between need() and supply().
        for(const message of pending)vm.send(...message);
        pending.length=0;
        await vm.block(buf.getChannelData(0),buf.getChannelData(1),offset);
        if(session!==token)return;
      }
      const source=audio.createBufferSource();
      source.buffer=buf;source.connect(out);
      source.onended=()=>nodes.delete(source);
      nodes.add(source);
      next=Math.max(audio.currentTime+.004,next);
      source.start(next);
      next+=buf.duration;
      const {attacks,starved,missing}=vm.stats();
      $('keyStatus').textContent=`${attacks} attacks · ${starved} starved · ${missing} missing`;
    }
  }
  async function start(indexBank,noteProgram){
    const audio=await unlock();
    const [index,n]=indexBank.region?[await indexBank.region(noteProgram),0]:[indexBank.index,noteProgram];
    const vm=await voice(index,n);
    const out=audio.createGain();out.gain.value=.18;out.connect(audio.destination);
    return {audio,out,vm,running:false,pending:[]};
  }
  async function send(code,n,v){
    const token=session;
    try{
      loading??=start(bank,program);
      const state=await loading;
      if(token!==session)return;
      active=state;
      if(state.running){state.pending.push([code,n,v]);return}
      state.vm.send(code,n,v);
      if(!state.running&&state.vm.active()){
        state.running=true;
        await pump(token,state);
        state.running=false;
      }
    }catch(e){if(token===session)fail(e)}
  }
  function release(id){
    if(!held.has(id))return;
    const key=held.get(id);held.delete(id);
    if(![...held.values()].includes(key))send(128,key,0);
    paint();
  }
  function press(id,key,velocity){
    if(panel.hidden||!panel.open||!$('sampler').open||!bank)return;
    if(!Number.isInteger(velocity)||velocity<1||velocity>127)return;
    stopAudio();
    $('sampleNote').value=key;
    $('sampleNote').dispatchEvent(new Event('input'));
    if(bank.kind==='PCM kit'){
      const zone=bank.index.presets[0].zones.find(z=>z.root===key);
      status('MIDI '+key+' · '+(zone?bank.index.sources[zone.file].file.name:'Empty slot'));
    }
    release(id);held.set(id,key);
    if(active?.audio.state==='suspended')active.audio.resume().catch(fail);
    send(144,key,velocity);
    paint();
  }
  function draw(){
    const kit=bank?.kind==='PCM kit';
    const zones=kit?bank.index.presets[0].zones:[];
    grid.replaceChildren();
    for(let n=base;n<base+16;n++){
      const b=document.createElement('button');
      b.value=n;
      const zone=zones.find(z=>z.root===n);
      const label=zone?bank.index.sources[zone.file].file.name:
        kit?'Empty':['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'][n%12]+(Math.floor(n/12)-1);
      const name=document.createElement('span');
      name.textContent=label.replace(/^\d+[_ -]+/,'').replace(/\.wav$/i,'');
      b.title=label;
      b.append(String(n),name);
      b.onpointerdown=e=>{
        if(e.button)return;
        b.setPointerCapture(e.pointerId);
        press('p'+e.pointerId,n,+level.value);
      };
      b.onlostpointercapture=b.onpointercancel=b.onpointerup=e=>release('p'+e.pointerId);
      b.onkeydown=e=>{
        if([' ','Enter'].includes(e.key)&&!e.repeat){e.preventDefault();press('k'+n,n,+level.value)}
      };
      b.onkeyup=e=>{if([' ','Enter'].includes(e.key))release('k'+n)};
      b.onblur=()=>release('k'+n);
      grid.append(b);
    }
    $('keyRange').textContent=base+'–'+(base+15);
    paint();
  }
  $('keysDown').onclick=()=>{stop();base=Math.max(0,base-16);draw()};
  $('keysUp').onclick=()=>{stop();base=Math.min(112,base+16);draw()};
  function detach(){
    if(input){input.onmidimessage=null;input.close().catch(()=>{});input=null}
    stop();
  }
  function ports(){
    const devices=[...access.inputs.values()].filter(p=>p.state==='connected');
    if(input&&!devices.includes(input))detach();
    $('keyInput').replaceChildren(new Option(devices.length?'Choose a MIDI input':'No MIDI inputs',''),
      ...devices.map(p=>new Option(p.name||p.id,p.id)));
    $('keyInput').value=input?.id||'';
    $('keyInput').hidden=false;
  }
  $('keyMIDI').onclick=async()=>{
    try{
      if(access){
        access.onstatechange=null;access=null;detach();
        $('keyMIDI').textContent='Connect MIDI';$('keyInput').hidden=true;
        return;
      }
      await unlock();
      access=await navigator.requestMIDIAccess({sysex:false});
      $('keyMIDI').textContent='Disconnect MIDI';
      access.onstatechange=ports;ports();
      if($('keyInput').options.length===2){
        $('keyInput').selectedIndex=1;$('keyInput').onchange();
      }
    }catch(e){fail(e)}
  };
  $('keyMIDI').hidden=!navigator.requestMIDIAccess;
  $('keyInput').onchange=()=>{
    detach();input=access.inputs.get($('keyInput').value);
    if(!input)return;
    input.onmidimessage=({data:[s,k,v]})=>{
      const id='m'+s%16+'/'+k,op=s&240;
      if(op===144&&v)press(id,k,v);
      else if(op===128||op===144)release(id);
      else if(op===176&&(k===120||k===123))stop();
      else if(op===176&&k===64&&loading)send(op,k,v);
    };
  };
  function bind(){
    stop();
    [bank,program]=selection();
    panel.hidden=!bank||!!bank.play&&!bank.region;
    if(panel.hidden){panel.open=false;return}
    const anchor=bank.kind==='PCM kit'?0:Math.min(127,Math.max(0,+$('sampleNote').value||0));
    base=16*Math.floor(anchor/16);
    draw();
  }
  panel.ontoggle=()=>{if(!panel.open)stop()};
  $('sampler').addEventListener('toggle',()=>{if(!$('sampler').open)stop()});
  addEventListener('blur',stop);
  document.addEventListener('visibilitychange',()=>{if(document.hidden)stop()});
  addEventListener('pagehide',detach);
  return {bind,stop};
}
