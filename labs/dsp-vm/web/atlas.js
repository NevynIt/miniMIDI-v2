;(() => {
  'use strict'
  const $ = id => document.getElementById(id)
  const pressed = (b, on) => b.setAttribute('aria-pressed',String(!!on))
  const bytes = id => Uint8Array.from(atob($(id).textContent),c => c.charCodeAt(0))
  const pad = id => String(id+1).padStart(3,'0')
  const hot = 'asdfghjk', notes = ['D4','E4','F4','G4','A4','B♭4','C5','D5']
  const keys = [62,64,65,67,69,70,72,74], chord = [50,53,57]
  const names = [], paths = [], pages = [], fingers = new Map(), playing = new Set()
  const voices = ['shared sine','shared envelope']
  const rate = 48000
  let engine, bank = -1, active = -1, latched = false, scan, ctx, scheduled = 0, pumpTimer
  let show, animation, started, oldLabel, oldUsage
  function fail(error) {
    $('error').hidden = false
    $('error').textContent = 'Atlas could not play. ' + error.message
  }
  function status(label, message, alert = false) {
    if (oldLabel === label + message) return
    oldLabel = label + message
    $('badge').textContent = label
    $('badge').toggleAttribute('data-alert',alert)
    $('message').textContent = message
  }
  function snapshot(tick = 5000) {
    return new Uint16Array(engine.memory.buffer,engine.view(tick),73)
  }
  function wave(id) {
    const data = new Int16Array(engine.memory.buffer,engine.plots()+id*768,384)
    const peak = Math.max(1,...data.map(Math.abs))
    const points = []
    for (let k=0;k<data.length;k+=2) points.push((k*168/382).toFixed(1)+' '+(26-data[k]*23/peak).toFixed(1))
    return '<path d="M'+points.join('L')+'"/>'
  }
  function focusBank(group) {
    if (bank===group) return
    bank=group
    ;[...$('banks').children].forEach((el,k)=>pressed(el,group===k))
    const tones=['var(--mint)','var(--blue)','var(--lilac)','var(--gold)']
    for (const [k,b] of [...$('sounds').children].entries()) {
      const id=bank*8+k
      const family=names[id].split(' ')[1]
      b.setAttribute('aria-label','Load and play '+names[id])
      b.innerHTML=`<span>${pad(id)} <i></i></span><svg aria-hidden="true" viewBox="0 0 168 52" preserveAspectRatio="none">${paths[id]}</svg><b>${family}</b>`
      b.style.setProperty('--tone',tones[Math.floor(k/2)])
      pressed(b,active===id)
    }
  }
  function paint(s,follow=true) {
    const [id,used,count,older,reads,hits,ejected]=s
    if(id!==active){
      active=id
      $('scope').innerHTML=paths[id]
      $('number').textContent='FM  /  '+pad(id)
      $('name').textContent=names[id]
      const carriers=8 - (id.toString(2).match(/1/g) || []).length
      $('algorithm').textContent='8 operators · '+carriers+(carriers===1?' carrier':' carriers')
      $('swap').textContent=id===127?'Try Felt Organ':'Try Neon Brass'
      for(const [k,b] of [...$('links').children].entries()){
        const joined=id & (1<<(6-k))
        pressed(b,joined)
        b.lastChild.textContent=joined?'→ OP '+(7-k):'↓ Mix'
      }
      if(follow) focusBank(id>>3)
      ;[...$('sounds').children].forEach((b,k)=>pressed(b,bank*8+k===id))
    }
    const identity=[id,used,count,older,reads,hits,ejected,s[7]].join(',')
    if(oldUsage===identity && !count) return
    oldUsage=identity
    $('size').textContent=used+' / 64 KiB'
    $('voices').textContent=count
    $('loads').textContent=reads
    $('hits').textContent=hits
    $('evictions').textContent=ejected
    const owners=[]
    for(let i=0;i<64;i++){
      const code=s[9+i]&255, n=s[9+i]>>8, current=code===id+2
      const flag=code===255?'':code<2?'shared':current?'selected':n?'held':'cached'
      const name=code===255?'free':code<2?voices[code]:names[code-2]
      const box=pages[i]
      if(box.dataset.cell!==String(s[9+i]) || box.className!==flag){
        box.dataset.cell=s[9+i]
        box.className=flag
        box.title=`Page ${i} · ${name}${n?' · '+n+' sounding':''}`
      }
      if(n) owners.push(`<b class="${current?'current':''}">${n} × ${name}</b>`)
    }
    const copy=owners.join(' ') || 'Play the keys or type A–K'
    if($('ownership').innerHTML!==copy) $('ownership').innerHTML=copy
  }
  function bus() {
    ctx ||= new AudioContext()
    if(ctx.state==='suspended') ctx.resume().catch(fail)
    return window.labSound.output(ctx)
  }
  function source(ptr,n,at,offset=0) {
    const output=bus(), node=ctx.createBufferSource()
    const buffer=ctx.createBuffer(1,n,rate), channel=buffer.getChannelData(0)
    const pcm=new Int16Array(engine.memory.buffer,ptr,n)
    for(let i=0;i<n;i++) channel[i]=pcm[i]/32768
    node.buffer=buffer
    node.connect(output)
    playing.add(node)
    node.onended=()=>{
      playing.delete(node)
      if(node===show) endShow()
    }
    node.start(at,offset)
    return node
  }
  // Twenty 48-frame blocks per scheduled chunk. Input is accepted only
  // between chunks, so the first new attack sees the committed program.
  function pump() {
    clearTimeout(pumpTimer)
    if(show) return
    try {
      if(scheduled<=ctx.currentTime) scheduled=ctx.currentTime+.006
      while(scheduled<ctx.currentTime+.042 && snapshot()[2]){
        source(engine.pump(),960,scheduled)
        scheduled+=.020
      }
      const s=snapshot()
      paint(s,false)
      if(s[2]) pumpTimer=setTimeout(pump,10)
    } catch (e){ stopAll(); fail(e) }
  }
  function live() {
    if(show) stopAll()
    bus()
  }
  function haltScan() {
    clearInterval(scan)
    scan=null
    $('tour').textContent='Fill the pool'
    pressed($('tour'),false)
  }
  function endShow() {
    show=null
    cancelAnimationFrame(animation)
    if(board>=0){
      resetBoard()
      status('Ready','The comparison has stopped.')
      return
    }
    $('progress').hidden=true
    $('play').textContent='▶ Play the switch'
    paint(snapshot())
    status('Returned','Felt Organ loaded again. All five seconds match the emulated Alpha.')
  }
  function stopAll() {
    clearTimeout(pumpTimer)
    haltScan()
    if(show) endShow()
    for(const node of playing){node.onended=null;node.stop()}
    playing.clear()
    scheduled=0
    engine.silence()
    latched=false
    fingers.clear()
    for(const b of $('keys').children)pressed(b,false)
    pressed($('hold'),false)
    $('hold').textContent='Hold D minor'
    paint(snapshot())
    status('Stopped','All voices released. The library stays in memory.')
  }
  function switchTo(id) {
    haltScan()
    live()
    const before=snapshot().slice()
    if(engine.choose(id,0)){
      status('Retained','Could not load the program. Try another sound.',true)
      return
    }
    engine.answer()
    const s=snapshot()
    const label=s[5]>before[5]?'Cache hit':s[6]>before[6]?'Replaced':'Loaded'
    const text=label==='Replaced'?names[before[0]]+' → '+names[id]+'. Evicted '+names[s[8]]+'.':
      label==='Cache hit'?names[id]+' was ready. No storage read.':names[id]+' linked to the shared sine and envelope.'
    status(label,text)
    paint(s)
    pump()
  }
  function latch() {
    live()
    latched=!latched
    let missed=false
    for(const key of chord) if(!engine.key(key,latched?85:0)) missed=true
    pressed($('hold'),latched)
    $('hold').textContent=latched?'Release chord':'Hold D minor'
    if(missed) status('Full','Eight voice slots. Release some keys and try again.',true)
    else status(latched?'Held':'Released',latched?'Load another sound and play a reply. This chord keeps '+names[active]+'.':'The original code stays pinned for the release.')
    pump()
  }
  function down(index,handle) {
    if(fingers.has(handle))return
    live()
    if(![...fingers.values()].includes(index) && !engine.key(keys[index],100)){
      status('Full','All eight voices are in use. Release a key.',true)
      return
    }
    fingers.set(handle,index)
    pressed($('keys').children[index],true)
    pump()
  }
  function up(handle) {
    if(!fingers.has(handle))return
    const index=fingers.get(handle)
    fingers.delete(handle)
    if(![...fingers.values()].includes(index)){
      engine.key(keys[index],0)
      pressed($('keys').children[index],false)
      pump()
    }
  }
  function fill() {
    if(show)stopAll()
    if(scan){
      haltScan()
      status('Paused','Stopped browsing at '+names[active]+'.')
      return
    }
    pressed($('tour'),true)
    $('tour').textContent='Stop filling'
    status('Browsing','Loading 127 programs. Watch the earlier notes stay pinned.')
    let index=1
    scan=setInterval(()=>{
      if(engine.choose(index,0)){
        haltScan()
        status('Retained','No page was available.',true)
        return
      }
      const s=snapshot()
      paint(s,false)
      if(++index===128){
        haltScan()
        focusBank(15)
        const hasFirst=s.subarray(9).some(x=>(x&255)===2)
        status('Pool full',hasFirst?'Felt Organ stayed in memory. Try Recall first.':'Felt Organ was evicted. Recall first to read it again.')
      }
    },16)
  }
  function damage() {
    if(show) stopAll()
    haltScan()
    const cells=snapshot().slice(9)
    const id=names.findIndex((_,k)=>!cells.some(x=>(x&255)===k+2))
    if(engine.choose(id,1)!==4) throw Error('Expected the changed object to be rejected.')
    status('Rejected','A damaged copy of '+names[id]+' failed its digest check. '+names[active]+' stays playable.',true)
  }
  function follow() {
    if(!show) return
    const k=Math.max(0,Math.min(4999,Math.floor((ctx.currentTime-started)*1000)))
    $('needle').style.width=k/50+'%'
    const s=snapshot(k)
    paint(s,false)
    if(k<2000)status('01 / 05','Felt Organ plays the opening phrase.')
    else if(k<2250)status('02 / 05','D minor holds. Neon Brass is next.')
    else if(k<3000)status('03 / 05','Neon Brass answers over the held chord. The original code stays pinned.')
    else if(k<3460)status('04 / 05','A warm return. Let the tails end, then make room for more sounds.')
    else status('05 / 05','A fresh read brings Felt Organ back for the last D.')
    animation=requestAnimationFrame(follow)
  }
  function take() {
    if(show){stopAll();return}
    stopAll()
    try {
      bus()
      const ptr=engine.concert()
      if(!ptr)throw Error('The performance could not load.')
      started=ctx.currentTime+.012
      show=source(ptr,240000,started)
      $('play').textContent='■ Stop the switch'
      $('progress').hidden=false
      focusBank(0)
      follow()
    } catch(e){stopAll();fail(e)}
  }
  // Render the measured switch times only when the player starts the comparison.
  const actual=JSON.parse($('aData').textContent)
  const buttons=[$('a16'),$('a32')]
  let board=-1
  function resetBoard(){
    board=-1
    buttons.forEach(b=>pressed(b,false))
    $('aTime').textContent='0.00 / 16 s'
    $('aNow').textContent='16 seconds · 137 notes · 67 evictions'
    $('aGraph').style.removeProperty('--at')
  }
  function followBoard(){
    if(board<0)return
    const t=Math.max(0,Math.min(16,ctx.currentTime-started))
    const ms=Math.floor(t*1000)
    $('aTime').textContent=t.toFixed(2)+' / 16 s'
    $('aGraph').style.setProperty('--at',t*6.25+'%')
    let line=ms<200?'Loading Felt Organ':ms<470?'Six keys held':ms<1180?'Neon Brass answers · 8 voices':
      ms<2070?'Release · the old voices finish':ms>=14670?'Felt Organ returns · 67 evictions':''
    if(!line){
      const id=Math.min(126,Math.floor((ms-2070)/100)+1)
      const row=actual[board].events[id+3]
      const late=row[0]>row[2]+70
      line=pad(id)+' · '+names[id]+(late?' → still '+names[id-1]:' · ready in '+(row[0]-row[2])+' ms')
    }
    $('aNow').textContent=line
    animation=requestAnimationFrame(followBoard)
  }
  function hearBoard(which,from){
    const offset=from ?? (board<0?0:Math.min(15.99,Math.max(0,ctx.currentTime-started)))
    stopAll()
    try {
      bus()
      const take=actual[which]
      if(!take.ptr){
        const data=new Uint32Array(engine.memory.buffer,engine.schedule133(),262)
        take.events.forEach(([tick,id],i)=>{data[i*2]=tick;data[i*2+1]=id})
        take.ptr=engine.replay133(take.hash)
        if(!take.ptr)throw Error('Replay disagrees with the board.')
      }
      const at=ctx.currentTime+.012
      board=which
      started=at-offset
      show=source(take.ptr,rate*16,at,offset)
      pressed(buttons[which],true)
      status('R133','Replaying Alpha · '+(which?32:16)+' KiB background reads.')
      followBoard()
    } catch(e){stopAll();fail(e)}
  }
  function traces(){
    const first=actual[1].events.find(([tick,,k])=>k>=2000 && k<14600 && tick>k+70)
    for(const [which,take] of actual.entries()){
      const track=$(which?'aBottom':'aTop')
      for(const [tick,,k] of take.events){
        if(k<2000 || k>=14600)continue
        const bar=track.appendChild(document.createElement('i'))
        bar.style.left=(k/160)+'%'
        bar.style.height=(tick-k)+'%'
        if(tick>k+70)bar.className='late'
      }
      buttons[which].onclick=()=>hearBoard(which)
    }
    $('aJump').onclick=()=>hearBoard(board<0?1:board,(first[2]-350)/1000)
    $('aStop').onclick=stopAll
  }
  function bind() {
    traces()
    for(let i=0;i<64;i++) pages.push($('pages').appendChild(document.createElement('i')))
    for(let n=8;n>=2;n--){
      const b=$('links').appendChild(document.createElement('button'))
      b.setAttribute('aria-label','Use operator '+n+' to modulate operator '+(n-1))
      b.innerHTML='<span>OP '+n+'</span><b></b>'
      b.onclick=()=>switchTo(active^(1<<(n-2)))
    }
    for(let i=0;i<16;i++){
      const b=$('banks').appendChild(document.createElement('button'))
      b.textContent=names[i*8].split(' ')[0]
      b.onclick=()=>focusBank(i)
    }
    for(let i=0;i<8;i++){
      const sound=$('sounds').appendChild(document.createElement('button'))
      sound.className='sound'
      sound.onclick=()=>switchTo(bank*8+i)
      const b=$('keys').appendChild(document.createElement('button'))
      b.innerHTML=`${notes[i]}<kbd>${hot[i].toUpperCase()}</kbd>`
      b.setAttribute('aria-label','Play '+notes[i]+', key '+hot[i])
      pressed(b,false)
      b.onpointerdown=e=>{
        if(e.button!==0)return
        e.preventDefault()
        b.setPointerCapture(e.pointerId)
        down(i,e.pointerId)
      }
      b.onlostpointercapture=b.onpointerup=b.onpointercancel=e=>up(e.pointerId)
      b.onclick=e=>{
        if(e.detail===0){down(i,b);setTimeout(()=>up(b),260)}
      }
    }
    window.addEventListener('keydown',e=>{
      const i=hot.indexOf(e.key.toLowerCase())
      if(i<0 || e.altKey || e.ctrlKey || e.metaKey || e.repeat)return
      e.preventDefault()
      down(i,'key'+e.code)
    })
    window.addEventListener('keyup',e=>up('key'+e.code))
    window.addEventListener('blur',()=>{ for(const k of [...fingers.keys()])up(k) })
    window.addEventListener('pagehide',stopAll)
    document.addEventListener('visibilitychange',()=>{ if(document.hidden)stopAll() })
    $('hold').onclick=latch
    $('swap').onclick=()=>switchTo(active===127?0:127)
    $('answer').onclick=()=>{live();engine.answer();pump()}
    $('tour').onclick=fill
    $('return').onclick=()=>switchTo(0)
    $('bad').onclick=damage
    $('panic').onclick=stopAll
    $('play').onclick=take
  }
  try {
    engine=new WebAssembly.Instance(new WebAssembly.Module(bytes('engine'))).exports
    engine._initialize()
    const mem=new Uint8Array(engine.memory.buffer)
    mem.set(bytes('disk'),engine.volume())
    if(!engine.boot()) throw Error('Pack verification failed.')
    for(let i=0;i<128;i++){
      const ptr=engine.title(i)
      if(!ptr)throw Error('Invalid instrument index.')
      names.push(new TextDecoder().decode(mem.subarray(ptr,mem.indexOf(0,ptr))))
      paths.push(wave(i))
    }
    bind()
    paint(snapshot())
    document.querySelector('main').inert=false
  } catch(e){fail(e)}
})()
