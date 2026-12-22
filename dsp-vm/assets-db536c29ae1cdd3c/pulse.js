;(() => {
  'use strict'
  const $ = id => document.getElementById(id)
  const mark = (el,on) => el.setAttribute('aria-pressed',String(!!on))
  const plots = [new Uint16Array(2000),new Uint16Array(2000)]
  const sources = new Set()
  let w,ctx,timer,next,mode=-1,phase=0,kit=true,hear=false,ended=false,redraw,epoch=0
  function fail(e){
    $('error').hidden=false
    $('error').textContent='Could not start Pulse Reed. '+e.message
  }
  function depths(value,source) {
    const low=value>>8,high=value&255
    $('kickDepth').value=$('kickNum').value=low
    $('hatDepth').value=$('hatNum').value=high
    $('writer').textContent=source
    for(const item of document.querySelectorAll('[data-mode]')){
      const m=+item.dataset.mode
      mark(item,low===(m&1?112:0) && high===(m&2?112:0))
    }
    if(mode<0)preview()
  }
  function trace(){
    const a=new Uint16Array(w.memory.buffer,w.scope(),60)
    for(let i=0;i<20;i++){
      plots[0][phase]=a[i*3]
      plots[1][phase]=a[i*3+1]
      phase=(phase+1)%2000
    }
  }
  function draw(){
    for(let lane=0;lane<2;lane++){
      const y=77+lane*82
      let path='M0 '+y
      const samples=plots[lane]
      for(let j=0;j<2000;j+=4){
        const peak=Math.max(samples[j],samples[j+1],samples[j+2],samples[j+3])
        path+='L'+(j*.4).toFixed(1)+' '+(y-peak*70/1024).toFixed(1)
      }
      $(lane?'high':'low').setAttribute('d',path+'L800 '+y+'Z')
    }
    $('cursor').setAttribute('transform','translate('+phase*.4+' 0)')
    $('cursor').setAttribute('opacity',mode<0?0:1)
    if(mode>=0) {
      $('counter').textContent=w.count(0)+' held · '+w.count(1)+' Reed attacks'
      $('clock').textContent=(w.count(3)/1000).toFixed(2)+' s'
    }
  }
  // Draw a real two-second kit bar silently before any playback.
  function preview(){
    if(!w.start_take(2))throw Error('Bank verification failed')
    phase=0
    w.route(1,1)
    for(let i=0;i<100;i++){w.process();trace()}
    w.panic()
    draw()
    $('title').textContent='Preview · 2 seconds'
    $('clock').textContent='120 BPM'
    $('counter').textContent='D4 · F4 · A4'
  }
  function stop(){
    ++epoch
    clearTimeout(timer)
    cancelAnimationFrame(redraw)
    for(const s of sources){s.onended=null;s.stop()}
    sources.clear()
    mode=-1
    w.panic()
    $('play').textContent='▶ Hold D minor'
    $('score').textContent='Play R99 take · 5 s'
    $('beat').disabled=false
    $('counter').textContent='0 held'
    $('title').textContent='Stopped'
    $('state').textContent='All voices stopped. Settings kept.'
    $('cursor').setAttribute('opacity',0)
  }
  function tick(){
    if(mode<0 || ended)return
    try {
      if(next<=ctx.currentTime)next=ctx.currentTime+.006
      while(next<ctx.currentTime+.046){
        w.route(+kit,+!hear)
        const pcm=new Int16Array(w.memory.buffer,w.process(),1920)
        trace()
        const data=ctx.createBuffer(2,960,48000)
        for(let lane=0;lane<2;lane++){
          const ch=data.getChannelData(lane)
          for(let j=0;j<960;j++)ch[j]=pcm[2*j+lane]/32768
        }
        const src=ctx.createBufferSource()
        src.buffer=data
        src.connect(labSound.output(ctx))
        const here=epoch
        sources.add(src)
        const last=mode===1 && w.count(3)>=5000
        src.onended=()=>{
          sources.delete(src)
          if(last && here===epoch)stop()
        }
        src.start(next)
        next+=.020
        if(last){ended=true;break}
      }
      cancelAnimationFrame(redraw)
      redraw=requestAnimationFrame(draw)
      if(!ended)timer=setTimeout(tick,12)
    } catch (e){stop();fail(e)}
  }
  function start(kind){
    if(mode===kind){stop();return}
    stop()
    try {
      ctx ||= new AudioContext()
      if(ctx.state==='suspended')ctx.resume().catch(fail)
      if(!w.start_take(kind))throw Error('Bank verification failed')
      phase=0
      for(const row of plots)row.fill(0)
      mode=kind
      ended=false
      $('beat').disabled=kind===1
      $(kind?'score':'play').textContent='■ Stop'
      $('title').textContent=kind?'R99 · Two bars + tail':'D minor · Live'
      $('state').textContent=kind?'Original R99 notes. Change the colour as they play.':'Keep the chord held. Try Dry, Kick, Hat and Both.'
      next=ctx.currentTime+.008
      tick()
    } catch(e){stop();fail(e)}
  }
  function strike(id){
    if(mode<0)start(0)
    if(mode<0)return
    w.drum(id,+$('strength').value)
    const b=$(id?'hat':'kick')
    b.classList.add('flash')
    setTimeout(()=>b.classList.remove('flash'),110)
  }
  try {
    const data=Uint8Array.from(atob($('wasm').textContent),s=>s.charCodeAt(0))
    w=new WebAssembly.Instance(new WebAssembly.Module(data)).exports
    w._initialize()
    if(!w.init())throw Error('Missing reference bar')
    $('play').onclick=()=>start(0)
    $('score').onclick=()=>start(1)
    $('panic').onclick=stop
    $('beat').onclick=()=>mark($('beat'),kit=!kit)
    $('hear').onclick=()=>mark($('hear'),hear=!hear)
    $('kick').onclick=()=>strike(0)
    $('hat').onclick=()=>strike(1)
    $('strength').oninput=()=>$('velocity').value=$('strength').value
    for(const b of document.querySelectorAll('[data-mode]'))
      b.onclick=()=>depths(w.panel(+b.dataset.mode,112),'Preset pad')
    $('kickDepth').oninput=$('hatDepth').oninput=()=>depths(w.write_depth(+$('kickDepth').value,+$('hatDepth').value),'Sliders')
    $('peer').onclick=()=>depths(w.delta(),'Delta · simulated')
    window.addEventListener('keydown',e=>{
      if(e.altKey||e.ctrlKey||e.metaKey||e.repeat)return
      const k=e.key.toLowerCase()
      if(k==='k'||k==='h'){e.preventDefault();strike(k==='k'?0:1)}
    })
    document.addEventListener('visibilitychange',()=>{if(document.hidden)stop()})
    window.addEventListener('pagehide',stop)
    depths(w.panel(3,112),'Preset pad')
    document.querySelector('main').inert=false
  } catch(e){fail(e)}
})()
