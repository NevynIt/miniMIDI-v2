import { simulate, evidence, compare, profiles, storeTrace, frames, slots, rate, roles } from './model.mjs'

const $ = id=>document.getElementById(id)
const text = (id,value)=>{ $(id).textContent = value }
const number = n=>n.toLocaleString('en-US')
const ms = n=>(n * 1000 / rate).toFixed(2) + ' ms'
const colour = ['#78f3cd','#87c5ff','#f6c578']
const noteName = n=>['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'][n%12]+(Math.floor(n/12)-1)
const clampSlot = k=>Math.max(0,Math.min(slots-1,Math.trunc(k || 0)))
let module, current, clean, stats, memory, span = slots, lead = 2, at = 5500
let preview, scanFrame, firstDirty, updating = 0, viewport = 0
let scoreNotes = [], displayNotes = []
const padSink = document.createElement('apc-key-25')
const pads = [], pixels = []
for (let i=0;i<40;i++) {
  const pad = document.createElement('i')
  pad.style.gridArea = (5-Math.floor(i/8))+' / '+(i%8+1)
  pad.title='Pad '+i
  $('pads').append(pad)
  pads.push(pad)
}
for (let i=0;i<22;i++) {
  const pixel = document.createElement('i')
  pixel.style.setProperty('--pixel',i<14?colour[0]:i<19?colour[2]:'#ff867c')
  pixel.title='Pixel '+i
  $('strip').append(pixel)
  pixels.push(pixel)
}

function prepareCanvas(id) {
  const canvas = $(id), w = canvas.clientWidth, h = canvas.clientHeight
  const dpr = window.devicePixelRatio || 1
  canvas.width = Math.round(w*dpr)
  canvas.height = Math.round(h*dpr)
  const ctx=canvas.getContext('2d')
  ctx.scale(dpr,dpr)
  return [ctx,w,h]
}

function wave() {
  const [ctx,w,h]=prepareCanvas('wave')
  const row = (h-26)/4
  viewport = Math.max(0,Math.min(slots-span,at-Math.floor(span/2)))
  const begin = viewport*frames, size = span*frames
  const divisions = w<480 ? 4 : 5
  ctx.font = '11px Plex,monospace'
  for (let d=0;d<=divisions;d++) {
    const x = Math.round(w*d/divisions)
    ctx.fillStyle = '#293037'
    ctx.fillRect(x,0,1,h-25)
    ctx.fillStyle='#98a6b0'
    ctx.textAlign = d===0 ? 'left' : d===divisions ? 'right' : 'center'
    ctx.fillText(((begin+size*d/divisions)/rate).toFixed(span===slots?2:3)+'s',x,h-7)
  }
  for (let ch=0;ch<4;ch++) {
    const mid = Math.floor(row*(ch+.5))
    ctx.fillStyle='#2d383f'
    ctx.fillRect(0,mid,w,1)
    const ink = [colour[1],'#ad946c',colour[2],colour[0]][ch]
    const sample = (run,i)=>ch===3?run.mix[i]:run.pcm[4*i+ch]
    const scale = row*.45/16384
    if (size <= w*2) {
      for (const run of [clean,current]) {
        ctx.beginPath()
        ctx.strokeStyle = run===clean ? '#ff8980' : ink
        for (let i=0;i<size;i++) ctx.lineTo(i*w/size,mid-scale*sample(run,begin+i))
        ctx.stroke()
      }
    } else {
      for (let x=0;x<w;x++) {
        const first=begin+Math.floor(x*size/w), last=begin+Math.floor((x+1)*size/w)
        let low=0,high=0,refLow=0,refHigh=0,dirty=false
        for (let i=first;i<last;i++) {
          const v=sample(current,i), ref=sample(clean,i)
          low=Math.min(low,v); high=Math.max(high,v)
          refLow=Math.min(refLow,ref); refHigh=Math.max(refHigh,ref)
          dirty ||= v!==ref
        }
        if (dirty) {
          ctx.fillStyle='#ff867c'
          ctx.fillRect(x,mid-refHigh*scale,1,(refHigh-refLow)*scale)
          ctx.fillRect(x,mid+row*.43,1,2)
        }
        ctx.fillStyle=ink
        if (high!==low) ctx.fillRect(x,mid-high*scale,1,Math.max(1,(high-low)*scale))
      }
    }
  }
}

function roll() {
  const [ctx,w,h] = prepareCanvas('roll')
  const unit=w/1800, dx=k=>w/2+(k-at)*unit
  const y=p=>Math.round((79-p)*(h-8)/31)
  ctx.fillStyle='#20282c'
  for (let i=0;i<=4;i++) ctx.fillRect(0,i*(h-5)/4+2,w,1)
  for (let i=0;i<9;i++) ctx.fillRect(i*w/8,0,1,h)
  for (const [k,p,end] of scoreNotes) {
    ctx.fillStyle=at>=k && at<end ? colour[0] : '#436e65'
    ctx.fillRect(dx(k),y(p),Math.max(1,(end-k)*unit-1),4)
  }
  ctx.fillStyle='#eee'
  ctx.fillRect(w/2,0,1,h)
}

function screens(k) {
  const keys=displayNotes.filter(([begin,,end])=>begin<=k && k<end).map(([,pitch])=>noteName(pitch))
  const count = current.boards[1].held[k]
  const ctx=$('oled').getContext('2d')
  ctx.clearRect(0,0,128,64)
  ctx.fillStyle='#96ddff'
  ctx.font='10px monospace'
  ctx.fillText('B / '+String(k).padStart(4,'0'),5,12)
  ctx.fillText(count+' HELD',83,12)
  ctx.font='bold 14px monospace'
  const caption = keys.join(' ') || '—'
  const offB = current.restart===1 && !current.epoch[k]
  ctx.fillText(offB?'NO D1':caption,5,31,118)
  $('oled').ariaLabel='Slot '+k+', '+count+' held. '+caption
  ctx.fillStyle='#4aa4da'
  for (let x=0;x<118;x++) {
    const i = k*frames+Math.floor(x*frames/118)
    ctx.fillRect(5+x,48-Math.round(current.pcm[i*4]/1300),1,2)
  }
  const lit = Math.min(22,Math.ceil(stats.peaks[0][k]*22/12000))
  pixels.forEach((p,i)=>p.classList.toggle('on',i<lit))
  $('strip').ariaLabel=lit+' of 22 lit, dry peak '+stats.peaks[0][k]
  const active=[]
  for (let i=0;i<40;i++) {
    const value=current.lights[k*40+i]
    if (value) active.push(i)
    if (pads[i].dataset.value===String(value)) continue
    if (!padSink.receive(padSink.ports.feedback,[0x96,i,value])) throw Error('R09 feedback rejected')
    const led=padSink.led(i)
    pads[i].dataset.value=String(value)
    pads[i].classList.toggle('on',!!led)
    pads[i].style.setProperty('--led',led?.color || 'transparent')
  }
  $('pads').ariaLabel='Lit pads '+(active.join(', ') || 'none')
  text('ledCount',active.length+' / 40 lit')
  text('held',count+' held')
  text('route',current.direct[k]?'Aligned dry':'Wet return')
  for (let id=0;id<3;id++) {
    const board=current.boards[id]
    const values=[board.missedBy[k],board.badBy[k],(board.lag[k]/6).toFixed(0)+' µs']
    const cells=$(roles[id].toLowerCase()+'Stats').querySelectorAll('strong')
    cells.forEach((el,i)=>{
      el.textContent=values[i]
      el.classList.toggle('warn',i<2 && values[i]>0)
    })
  }
}

function notesFor(run) {
  const notes=[]
  for (const [k,,,status,pitch] of run.played) {
    const prev=notes.find(n=>n[1]===pitch && n[2]===slots)
    if (prev) prev[2]=k
    if (status===144) notes.push([k,pitch,slots])
  }
  if (run.restart===1) {
    const cut=run.cut-run.hop
    for (const n of notes) if (n[0]<cut && n[2]>cut) n[2]=cut
  }
  return notes
}

function inspect(slot, redraw = false) {
  at=clampSlot(slot)
  $('slot').value=at
  $('scrub').value=at
  $('prev').disabled=at===0
  $('next').disabled=at===slots-1
  text('frame','Frame '+number(at*frames))
  text('elapsed',(at*frames/rate).toFixed(4)+' s')
  text('position','Through slot '+number(at))
  if (redraw || span!==slots) wave()
  $('cursor').style.left=((at-viewport)*100/span)+'%'
  roll()
  screens(at)
  const source = clean.played.findLast(row=>row[0]<=at)?.[0] ?? clean.played[0][0]
  const hops = [source, current.receipts[0][source], current.receipts[1][source]]
  const done = current.played.some(row=>row[0]===source)
  Array.from($('hops').children).forEach((btn,i)=>{
    const slot = hops[i]
    btn.disabled = slot<0
    btn.dataset.k = slot
    btn.title = i===0 ? 'Scheduled batch' : 'Tag at A for score slot '+source
    btn.querySelector('b').textContent = slot>=0 ? slot : done ? 'No tag' : 'Skipped'
    if (slot===at) btn.setAttribute('aria-current','true')
    else btn.removeAttribute('aria-current')
  })
  for (const row of $('log').querySelectorAll('[aria-current]')) row.removeAttribute('aria-current')
  for (const row of $('log').querySelectorAll('[data-k="'+at+'"]')) row.setAttribute('aria-current','true')
}

function reveal(k) {
  const rows = [...$('log').children]
  const row=rows.find(b=>Number(b.dataset.k)>=k) || rows.at(-1)
  if (row) $('log').scrollTop+=row.getBoundingClientRect().top-$('log').getBoundingClientRect().top-50
}

function logEvents() {
  const log = $('log')
  log.replaceChildren()
  for (const [k,board,kind,detail] of current.events) {
    const button=document.createElement('button')
    button.dataset.k=k
    button.innerHTML='<b>'+k+'</b>'+board+'<span>'+kind+' · '+detail+'</span>'
    log.append(button)
  }
}

function diagnostics() {
  const r=current, s=stats
  const queue=r.queue.join(' / ')+' µs'
  text('waitText',queue+(r.block?' + '+r.block+' µs bursts':''))
  const story={
    clean:'A schedules the score. B renders each note. C returns a dry copy and adds a 250 ms repeat.',
    slow:'B takes 860 µs every 120 jobs. Compare leads +1 and +2. The synth advances even when a late block misses its slot.',
    drop:'A loses the release batch at slot '+(r.tabs?1140:1490)+'. B keeps the key state. A silent envelope can hide this loss in the waveform.',
    restartC:'C starts with empty history. A uses delayed dry until C has a valid epoch and reaches the wet boundary.',
    restartB:'Restarting B clears its voices. Missing attacks stay skipped. C keeps its own delay history.',
    stale:'A sends the old epoch. C rejects it and A keeps the aligned dry route.'
  }
  text('story',story[r.fault])
  const delay=n=>n<0?'No signal':number(n-19200)+' fr · '+ms(n-19200)
  const rows=[
    ['First note to dry',delay(s.onset[0])],['First note to echo output',delay(s.onset[2])],
    ['B attacks / releases',s.attacks+' / '+s.releases],
    ['Missing release tags B / C',s.missing.join(' / ')],
    ['Late sends A / B / C',r.boards.map(b=>number(b.misses)).join(' / ')],
    ['Worst elapsed µs¹',r.boards.map(b=>Math.ceil(b.peakLag/6)).join(' / ')],
    ['Changed dry / bypass / echo',s.differences.slice(0,3).map(number).join(' / ')],
    ['Changed tags / return',s.differences.slice(3).map(number).join(' / ')]
  ]
  if (r.restart) {
    const returned=r.epoch.indexOf(2)
    rows.push(['Epoch 2 at A',returned<0?'No return':'Slot '+returned])
    if (r.restart===2) {
      rows.push(['Aligned dry',number(r.direct.reduce((a,b)=>a+b,0))+' slots'])
      const wetAt=r.direct.indexOf(0,r.cut)
      rows.push(['Wet restored',wetAt<0?'No return':'Slot '+wetAt])
      rows.push(['Fresh repeat',s.fresh<0?'None':'Frame '+number(s.fresh)])
    }
  }
  $('numbers').innerHTML=rows.map(([k,v])=>'<div><dt>'+k+'</dt><dd>'+v+'</dd></div>').join('')
  text('match','¹ Modelled time from input completion, including queue wait. '+
       (r.tabs?'R10 preserved target offsets and dispatch order. Measured browser p95 interval error was '+records.router.p95.voices+' ms at Voices and '+records.router.p95.pads+' ms at Pads.':'Physical R02 peak jobs were 132 / 214 / 111 µs in ordinary runs. B reached 867 µs under load.'))
  firstDirty=s.touched.indexOf(1)
  $('jump').hidden=firstDirty<0
  $('diff').classList.toggle('changed',firstDirty>=0)
  text('diff',firstDirty<0?'PCM and tags match clean run':number(s.differences[4])+' changed return samples · '+number(s.differences[3])+' changed tags')
}

function capacity(profile) {
  const m=memory
  $('fittedRow').hidden=!profile.psram
  text('cpu',profile.isa+' · '+profile.clock+' MHz')
  $('memory').innerHTML=[['A internal',m.internal,m.ram],['A PSRAM',m.external,m.bank]].map(([label,used,total])=>
    '<div class="metric"><span>'+label+'</span><b>'+(total?number(used)+' / '+number(total)+' B':'Absent')+'</b></div>'+
    '<div class="track"><i style="width:'+(total?used*100/total:0)+'%"></i></div>').join('')
  const detail=profile.psram && !m.bank ? ' Missing bank, internal capture only.' : ''
  text('limit','A retains '+number(m.capacity)+' slots ('+ms(m.capacity*frames)+') of four-channel data starting at slot '+number(m.first)+'.'+detail+
    ' The full graph uses host memory. Hot state and reserves use '+number(m.hot)+' B on A and '+number(m.common)+' B each on B and C. Flash and SD store no capture. Clock labels describe profiles. Job assumptions stay fixed.')
}

function stopScan() {
  cancelAnimationFrame(scanFrame)
  scanFrame=0
  text('scan','Scan')
  $('scan').setAttribute('aria-pressed','false')
}

function segments(group,n) {
  for (const b of $(group).children) b.setAttribute('aria-pressed',String(+b.dataset.n===n))
}

function failure(err) {
  stopScan()
  console.error(err)
  text('observed','Could not verify this run. '+err.message)
  $('observed').className='mismatch'
}

async function update(move=false) {
  preview?.stop()
  const token=++updating
  stopScan()
  const profile=profiles[+$('profile').value]
  const fitted=$('fitted').checked
  const tabs=!!+$('score').value, fault=$('fault').value
  const block=$('load').checked ? (fitted && profile.psram ? 600 : 360) : 0
  const queue=roles.map(role=>{
    const el=$('wait'+role)
    el.value=Math.max(0,Math.min(1800,Math.trunc(+el.value)))
    return +el.value
  })
  if (!clean || clean.tabs!==tabs || clean.lead!==lead) clean=simulate(module,{lead,tabs})
  current=fault==='clean' && !block && !queue.some(Boolean) ? clean : simulate(module,{lead,tabs,fault,queue,block})
  stats=compare(current,clean)
  scoreNotes=notesFor(clean)
  displayNotes=notesFor(current)
  memory=storeTrace(current,profile,fitted)
  capacity(profile)
  diagnostics()
  logEvents()
  if (move) at=({clean:tabs?606:5500,slow:lead===1?662:660,drop:tabs?1140:1490,
                 restartC:1400,restartB:1537,stale:1632})[fault]
  inspect(at,true)
  reveal(at)
  text('observed','Checking the retained digests…')
  const result=await evidence(current,records)
  if (token!==updating) return
  const el=$('observed')
  el.title=result?.hash || ''
  el.className=!result?'unverified':result.match?'':'mismatch'
  el.textContent=!result?'Model only · No matching physical take':(result.match?'✓ Matches ':'Mismatch · ')+result.name+' · RP2040 reference'
  document.body.dataset.ready=String(token)
}

function seek(k) {
  stopScan()
  inspect(k)
}

function connect() {
  for (const id of ['score','fault','profile','waitA','waitB','waitC','load','fitted']) {
    $(id).onchange=()=>update(id==='score' || id==='fault').catch(failure)
  }
  $('lead').onclick=e=>{
    if (!e.target.dataset.n) return
    lead=+e.target.dataset.n
    segments('lead',lead)
    update(true).catch(failure)
  }
  $('zoom').onclick=e=>{
    if (!e.target.dataset.n) return
    span=+e.target.dataset.n
    segments('zoom',span)
    inspect(at,true)
  }
  $('slot').onchange=()=>seek(+$('slot').value)
  $('slot').onkeydown=e=>{if(e.key==='Enter') $('slot').blur()}
  $('scrub').oninput=e=>seek(+e.target.value)
  // A click moves within the visible window. Dragging keeps that original
  // window until release, even when the zoomed plot follows the new cursor.
  let start
  function pointer(e) {
    const rect=$('graph').getBoundingClientRect()
    seek(start+Math.min(span-1,Math.max(0,Math.floor(span*(e.clientX-rect.x)/rect.width))))
  }
  $('scrub').onpointerdown=e=>{
    e.preventDefault()
    $('scrub').focus({preventScroll:true})
    $('scrub').setPointerCapture(e.pointerId)
    start=viewport
    pointer(e)
  }
  $('scrub').onpointermove=e=>{if($('scrub').hasPointerCapture(e.pointerId)) pointer(e)}
  $('prev').onclick=()=>seek(at-1)
  $('next').onclick=()=>seek(at+1)
  $('finish').onclick=()=>seek(slots-1)
  $('jump').onclick=()=>{ seek(firstDirty); reveal(at) }
  $('hops').onclick=e=>{
    const button=e.target.closest('button')
    if(button && !button.disabled) seek(+button.dataset.k)
  }
  $('log').onclick=e=>{
    const row=e.target.closest('button')
    if(row) seek(+row.dataset.k)
  }
  $('scan').onclick=()=>{
    if (scanFrame) return stopScan()
    const begin=at===slots-1?0:at, origin=performance.now()
    const advance=now=>{
      inspect(begin+(now-origin)*rate/(frames*1000))
      if (at===slots-1) stopScan()
      else scanFrame=requestAnimationFrame(advance)
    }
    text('scan','Pause')
    $('scan').setAttribute('aria-pressed','true')
    scanFrame=requestAnimationFrame(advance)
  }
  $('reset').onclick=()=>{
    preview.mute()
    for (const select of document.querySelectorAll('select')) select.selectedIndex=0
    for (const role of roles) $('wait'+role).value=0
    $('load').checked=false
    $('fitted').checked=true
    lead=2
    span=slots
    segments('lead',lead)
    segments('zoom',span)
    update(true).catch(failure)
  }
  $('export').onclick=()=>{
    const csv=['slot,frame,board,event,detail',...current.events.map(([k,...row])=>[k,k*frames,...row].join(','))]
    const a=document.createElement('a')
    a.href=URL.createObjectURL(new Blob([csv.join('\n')+'\n'],{type:'text/csv'}))
    a.download='stack-'+(current.tabs?'R10':'R02')+'-'+current.fault+'-lead'+lead+'.csv'
    a.click()
    setTimeout(()=>URL.revokeObjectURL(a.href),1000)
  }
  window.addEventListener('resize',()=>inspect(at,true))
  document.addEventListener('visibilitychange',()=>{if(document.hidden) stopScan()})
}

async function setup() {
  for (const el of document.querySelectorAll('.stats')) {
    el.innerHTML=['Late TX','Rejected RX','Job + wait'].map(label=>
      '<div><span>'+label+'</span><strong></strong></div>').join('')
  }
  text('method','R02 digests cover all 240,000 frames of dry, bypass, echo and tags. R23 covers 67,200 selected mono frames from slot 600 through 2699. The original measurements used RP2040 at 120 MHz. The clocks, restarts and memory placements here are simulations. Sound follows the computed return. Playback timing never drives the model.')
  text('ledNote','R20’s retained paired observations confirm '+records.led.positions+' pad positions. Palette colour zero cleared the tested lights, while Note Off left them lit on the physical panel. Custom RGB showed no visible effect. The separate strip trace covered '+records.led.strip+' position and colour combinations.')
  module=await WebAssembly.compile(Uint8Array.from(atob(binary),c=>c.charCodeAt(0)))
  await document.fonts.ready
  await update(true)
  preview=pcmPreview(()=>({samples:current.mix,name:'A return'}))
  connect()
}
setup().catch(failure)
