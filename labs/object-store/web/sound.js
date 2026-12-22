// The preference is shared across labs. Only a play gesture opens the output.
const sound=(()=>{
  const button=$('sound'), playButton=$('audition'), picker=$('listenPick');
  const soundKey='minimidi.sound';
  const bank=new Map();
  let enabled=false, view, context, master, playing, animation;
  const stamp=seconds=>Math.floor(seconds/60)+':'+String(Math.floor(seconds%60)).padStart(2,'0');
  const selectedClip=()=>bank.get(view)?.clips[+picker.value||0];
  function clock(at=0){
    const len=selectedClip()?.seconds||0;
    $('listenBar').value=len?Math.min(at/len,1):0;
    $('listenClock').textContent=len?stamp(at)+' / '+stamp(len):'—';
  }
  function controls(){
    const clip=selectedClip();
    button.setAttribute('aria-pressed',String(enabled));
    button.innerHTML=icon(enabled?'soundOn':'soundOff')+'<span>'+(enabled?'Mute sound':'Enable sound')+'</span>';
    playButton.disabled=!enabled||!clip;
    playButton.innerHTML=icon(playing?'stopSound':'play')+'<span>'+(playing?'Stop preview':'Play preview')+'</span>';
    $('listenTitle').textContent=clip?.name||'Preview unavailable';
    $('listenHint').textContent=clip?(enabled?clip.description:'Enable sound in the header to listen.'):bank.get(view)?.empty||'Preparing preview…';
    $('listen').classList.toggle('auditioning',!!playing);
    clock();
  }
  function stop(finished=false){
    const current=playing;
    if(!current)return;
    playing=null;
    cancelAnimationFrame(animation);
    current.source.onended=null;
    current.source.disconnect();
    current.source.stop();
    current.clip.finish?.(finished);
    controls();
    if(finished)clock(current.clip.seconds);
    $('listenStatus').textContent=finished?'Preview complete.':'Preview stopped.';
  }
  function closeOutput(message='Preview stopped.'){
    const old=context;
    context=null;
    if(master){
      master.gain.cancelScheduledValues(0);
      master.gain.value=0;
      master.disconnect();
      master=null;
    }
    stop();
    if(old&&old.state!=='closed')old.close().catch(()=>{});
    controls();
    $('listenStatus').textContent=message;
  }
  function fail(ctx){
    if(ctx!==context)return;
    closeOutput('Sound unavailable.');
    $('listenHint').textContent='Browser audio unavailable. Check your sound permissions and try again.';
  }
  function setEnabled(on){
    if(enabled===on)return;
    enabled=on;
    if(!on)return closeOutput('Sound muted.');
    controls();
    $('listenStatus').textContent='Sound enabled. Choose Play preview to listen.';
  }
  function restorePreference(){
    let value;
    try{value=localStorage.getItem(soundKey)}catch{return}
    setEnabled(value==='on');
  }
  button.onclick=()=>{
    setEnabled(!enabled);
    // Keep the in-page choice if storage is blocked or full.
    try{localStorage.setItem(soundKey,enabled?'on':'off')}catch{}
  };
  window.addEventListener('storage',event=>{
    if(event.key!==soundKey&&event.key!==null)return;
    try{if(event.storageArea&&event.storageArea!==localStorage)return}catch{return}
    setEnabled(event.key===soundKey&&event.newValue==='on');
  });
  window.addEventListener('pageshow',restorePreference);
  restorePreference();
  function output(){
    if(!context||context.state==='closed'){
      const Output=window.AudioContext||window.webkitAudioContext;
      context=new Output({latencyHint:'interactive'});
      master=context.createGain();
      master.gain.value=.45;
      master.connect(context.destination);
    }
    return context;
  }
  function play(startAt=0){
    const clip=selectedClip();
    if(!clip||!enabled)return;
    stop();
    try{
      const ctx=output();
      const samples=clip.render();
      if(!samples){
        $('listenHint').textContent='Could not verify the performance. Load it again before listening.';
        $('listenStatus').textContent='Preview unavailable.';
        return;
      }
      const buffer=ctx.createBuffer(clip.right?2:1,samples.length,48000);
      buffer.copyToChannel(samples,0);
      if(clip.right)buffer.copyToChannel(clip.right(),1);
      const source=ctx.createBufferSource();
      source.buffer=buffer;
      source.connect(master);
      const entry=playing={source,clip};
      source.onended=()=>{if(playing===entry)stop(true)};
      clip.begin?.();
      const when=ctx.currentTime;
      source.start(when,startAt);
      controls();
      $('listenStatus').textContent='Playing '+clip.name+'.';
      if(ctx.state!=='running')ctx.resume().catch(()=>fail(ctx));
      function progress(){
        if(playing!==entry)return;
        const at=Math.min(clip.seconds,startAt+ctx.currentTime-when);
        clock(at);
        clip.position?.(at);
        animation=requestAnimationFrame(progress);
      }
      progress();
    }catch{fail(context)}
  }
  function refresh(){
    const list=bank.get(view)?.clips||[];
    const old=picker.value;
    picker.replaceChildren(...list.map((clip,i)=>new Option(clip.name,String(i))));
    picker.hidden=list.length<2;
    $('listenTitle').hidden=!picker.hidden;
    if(list[old])picker.value=old;
    controls();
  }
  function select(key){
    stop();
    view=key;
    picker.replaceChildren();
    refresh();
  }
  function set(key,clips,empty){
    if(view===key)stop();
    bank.set(key,{clips,empty});
    if(view===key)refresh();
  }
  picker.onchange=()=>{stop();controls()};
  playButton.onclick=()=>playing?stop():play();
  window.addEventListener('pagehide',()=>closeOutput());
  document.addEventListener('visibilitychange',()=>{if(document.hidden)closeOutput()});
  document.addEventListener('keydown',e=>{if(e.key==='Escape'&&playing)stop()});
  document.querySelector('.brand').addEventListener('click',()=>closeOutput());
  // Native modal dialogs make header controls inaccessible until closed.
  document.addEventListener('beforetoggle',e=>{
    if(e.target instanceof HTMLDialogElement&&e.newState==='open')stop();
  },true);
  return {select,set,play,stop,enabled:()=>enabled,streams:()=>view==='streams'&&!!playing};
})();

// Only compiled code is shared. Each card and all interpreter state are
// private, including the temporary instance used to audition a proposed edit.
let performanceModule;
function performanceEngine(image){
  performanceModule??=new WebAssembly.Module(decode(data.restore.wasm));
  const api=new WebAssembly.Instance(performanceModule).exports;
  api._initialize();
  const mem=new Uint8Array(api.memory.buffer),decoder=new TextDecoder();
  const from=ptr=>decoder.decode(mem.subarray(ptr,mem.indexOf(0,ptr)));
  if(image)mem.set(image,api.image());
  return {api,mem,state:()=>JSON.parse(from(api.state())),run:(op,arg=0)=>from(api.action(op,arg))};
}

// The two sampler views share the same 48 kHz mono sample representation.
function pcmClip(name,description,pcm,level=1){
  return {name,description,seconds:pcm.length/48000,render:()=>Float32Array.from(pcm,x=>x*level/32768)};
}

// Bounded, mono preview voices. Work entirely in memory so Stop and Mute
// need to cancel only one source, even when many events share a frame.
const music=(()=>{
  const hz=48000, tau=2*Math.PI;
  function pluck(out,start,end,note,strength,tone=0,rate=1,fill=null){
    const freq=440*2**((note-69)/12)*rate;
    const tail=tone===4?.09:.18;
    let seed=start+note+1;
    const until=Math.min(out.length,end+Math.round(hz*tail));
    for(let i=start;i<until;i++){
      const t=(i-start)/hz, phase=tau*freq*t;
      const att=Math.min(1,t/.004);
      const release=i<end?1:(until-i)/Math.max(1,until-end);
      const env=att*release*release;
      let y;
      if(tone===1){ // kick
        y=Math.sin(tau*(freq*.85*t+2.6*(1-Math.exp(-45*t))))*Math.exp(-18*t);
      }else if(tone===2||tone===3){
        seed=(Math.imul(seed,1664525)+1013904223)>>>0;
        const noise=seed/2147483648-1;
        y=tone===2?(.53*noise+.38*Math.sin(phase*2.6))*Math.exp(-20*t):
          .43*noise*Math.exp(-62*t);
      }else{
        const rich=tone===4?.18:.44;
        y=Math.sin(phase+rich*Math.exp(-12*t)*Math.sin(2*phase))*Math.exp(-(tone===4?2:4.7)*t);
        y+=.16*Math.sin(phase*2.002)*Math.exp(-14*t);
      }
      out[i]+=y*env*strength*(fill?fill(i):1);
    }
  }
  function finish(out){
    const fade=Math.min(out.length,960);
    for(let i=0;i<fade;i++)out[out.length-1-i]*=i/fade;
    return out;
  }
  function afterglow(){
    const out=new Float32Array(12*hz),held=new Map();
    function release(note,end){
      const [start,track,,key,velocity]=note;
      const tone=[1,2,3,0,4,0][track],gain=[.34,.27,.15,.13,.24,.135][track];
      pluck(out,start,end,key,gain*velocity/127,tone);
    }
    for(const event of data.afterglow){
      const [frame,track,status,key,velocity]=event,id=track*128+key;
      if((status&240)===144&&velocity){
        if(!held.has(id))held.set(id,[]);
        held.get(id).push(event);
      }else if(held.get(id)?.length)release(held.get(id).shift(),frame);
    }
    for(const list of held.values())for(const note of list)release(note,out.length);
    return finish(out);
  }
  function studio(verified,count){
    const clips=[];
    if(verified)clips.push({name:'Afterglow',seconds:12,description:'AFTER.MMS · Studio score with browser instruments',render:afterglow});
    // R34 service.hpp dispatches alternating note-on/off at 1 ms, fixed
    // velocity 88, keys 48–71. Slow that exact test sequence down 64 times.
    const pairs=Math.floor(count/2),n=Math.min(24,pairs),gate=64*48;
    if(n)clips.push({name:'MIDI test',seconds:n*.128,description:n+' note pairs from the simulated transfer · 64× slower',render:()=>{
      const out=new Float32Array(2*gate*n);
      for(let i=0;i<n;i++)pluck(out,i*gate*2,(2*i+1)*gate,48+(pairs-n+i)%24,.32*88/127);
      return finish(out);
    }});
    return clips;
  }

  function buffers(){
    const ticks=hz/64,out=new Float32Array(1024*ticks);
    const roots=[50,46,53,48],steps=[0,7,12,15,19,15,12,7],pitch=+$('pitch').value/100;
    // A sixteenth every eight reads. Each sounding part follows the WASM
    // buffer just before refill. Interpolate over 1 ms to soften dropouts.
    const gain=slot=>i=>{
      const read=Math.floor(i/ticks),at=10*read+2+slot;
      const g=Math.sqrt(historyF[at]),p=i%ticks;
      if(!read||p>=48)return g;
      const prev=Math.sqrt(historyF[at-10]);
      return prev+(g-prev)*p/48;
    };
    for(let beat=0;beat<128;beat++){
      const read=beat*8,at=read*ticks,slot=beat%streams;
      const root=roots[Math.floor(beat/16)%4];
      const accent=.18+.115*Math.min(1,trace[read+slot]/2000);
      const note=root+steps[beat%8]+(beat%8===3||beat%8===5?Number(root!==50):0);
      pluck(out,at,at+ticks*6,note,accent,0,pitch,gain(slot));
      if(beat%4===0&&streams>1)
        pluck(out,at,at+ticks*25,root-12,.22,4,pitch,gain((slot+1)%streams));
    }
    return finish(out);
  }
  return {studio,buffers};
})();
