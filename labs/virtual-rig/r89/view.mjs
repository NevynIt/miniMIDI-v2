import {openPatch, project, wired, online, JOIN, FILL, CLEAR, CONNECT, CUT} from './host.mjs'

const $ = selector => document.querySelector(selector)
const colors = ['#78f3cd','#90caff','#f8c071','#ddacff','#ff9e92','#c6e983']
const pitch = key => ['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'][key%12] + (Math.floor(key/12)-1)
const number = n => String(n).padStart(2,'0')
const bankNames = [['Keys','Score'],['01–03','04–06'],['01–03','04–06'],['Main','Print']]
const tint = p => colors[p.slot]
const name = (p,group) => {
  if (!group || p.role === 1) return p.label
  if (p.role === 0) return p.slot === 0 ? 'Keys A + B' : 'Chords + Steps'
  if (p.role === 2) return p.name
  return bankNames[3][p.bank] + (p.id < p.pair ? '' : ' ×')
}
const control = id => $('#'+id)
function message(text, warn=false) {
  $('#message').textContent = text
  $('#message').classList.toggle('warn', warn)
}
function describe(cell, ports) {
  const part = link => link.map(i=>ports[i].label).join(' → ')
  const connected = cell.links.map((link,i) => part(link) + (cell.mask & (1<<i) ? ' connected' : ' open'))
  return connected.join(', ') + '. ' + (!cell.enabled ? 'Offline' :
    ({2:'Connect',3:'Disconnect',4:'Complete pair',5:'Disconnect pair'})[cell.op])
}
function matrix(p,ports,audio,group,s) {
  const table = `<table class="${audio?'audio':''} ${group?'bundled':''}">
    <thead><tr><th scope="col">${group?'Pair':'Port'} →</th>
    ${p.sinks.map(to=>`<th scope="col" aria-disabled="${!online(s,to.id)}">${name(to,group)}
      <span class="id">${group && audio ? (to.id < to.pair ? 'L R' : 'R L') : '#'+number(to.id)}</span></th>`).join('')}
    </tr></thead><tbody>${p.sources.map((from,i)=>`<tr style="--tint:${tint(from)}">
      <th scope="row" aria-disabled="${!online(s,from.id)}">${name(from,group)}</th>
      ${p.cells.slice(i*p.sinks.length,(i+1)*p.sinks.length).map(c=>{
        const partial = group && (c.mask===1 || c.mask===2)
        const state = partial ? 'mixed' : String(!!c.mask)
        const title = describe(c,ports)
        let symbol = ''
        if (!c.enabled) symbol='–'
        else if (group && c.mask) symbol=c.mask===3 ? '2/2' : '1/2'
        return `<td><button class="cell" data-patch="${c.a}-${c.b}" data-mask="${c.mask}"
          aria-pressed="${state}" aria-label="${title}" title="${title}" ${c.enabled?'':'disabled'}>
          ${c.enabled?'<i></i>':''}${symbol}</button></td>`
      }).join('')}</tr>`).join('')}</tbody></table>`
  return `<div class="scroll">${table}</div><div class="legend"><span><i></i> Open</span>
    ${group?'<span><i class="half"></i> First only</span><span><i class="half" style="transform:rotate(180deg)"></i> Second only</span>':''}
    <span><i class="full"></i> ${group?'Both':'Connected'}</span>${s.running===5?' · – Offline':''}</div>`
}

function banks(p,ports,layer,s) {
  const {left,right,selected} = layer, from=selected[left]
  const bank = (kind,side,index)=>`<div><div class="caption">${side==='left'?'Outputs':'Inputs'}</div>
    <div class="tabs" role="group" aria-label="${side} bank">${bankNames[kind].map((n,i)=>
      `<button data-${side}="${i}" aria-pressed="${i===index}">${n}</button>`).join('')}</div></div>`
  const jack = (port,source)=>{
    const id=port.id, enabled=online(s,id)
    const active=source ? id===from : wired(s,from,id)
    const title = !enabled ? port.label+' offline' : source ? 'Select '+port.label :
      describe(p.cells.find(c=>c.a===from && c.b===id),ports)
    return `<button class="jack" data-${source?'from':'to'}="${id}" aria-pressed="${active}"
      aria-label="${title}" title="${title}" style="--tint:${tint(source ? port : ports[from])}" ${enabled?'':'disabled'}>
      ${source?'':'<i></i>'}<span class="id">#${number(id)}</span>${port.label}${source?'<i></i>':''}</button>`
  }
  return `<div class="bank-select">${bank(p.sources[0].role,'left',left)}${bank(p.sinks[0].role,'right',right)}</div>
    <div class="wires">
      <div class="jacks">${p.sources.map(port=>jack(port,true)).join('')}</div>
      <svg aria-hidden="true">${p.cells.filter(c=>c.mask).sort((a,b)=>(a.a===from)-(b.a===from)).map(c=>
        `<path data-edge="${c.a}-${c.b}" class="${c.a===from?'selected':''}" stroke="${tint(ports[c.a])}"/>`).join('')}</svg>
      <div class="jacks">${p.sinks.map(port=>jack(port,false)).join('')}</div>
    </div>`
}

function drawCables() {
  const svg=$('.wires svg')
  if (!svg) return
  const origin=svg.getBoundingClientRect()
  for (const path of svg.children) {
    const [a,b]=path.dataset.edge.split('-')
    const left=$(`[data-from="${a}"]`).getBoundingClientRect()
    const right=$(`[data-to="${b}"]`).getBoundingClientRect()
    const x=left.right-origin.left, y=left.top+left.height/2-origin.top
    const u=right.left-origin.left, v=right.top+right.height/2-origin.top
    const d=(u-x)*0.46
    path.setAttribute('d',`M${x} ${y} C${x+d} ${y} ${u-d} ${v} ${u} ${v}`)
  }
}

function monitor(x) {
  // Fixed 32 ms observation window, copied directly from the two main sinks.
  const canvas=$('#wave'), pen=canvas.getContext('2d')
  const sources=[22,23].map(id=>new Int32Array(x.memory.buffer,x.pcm(id),32))
  const length=1536, wave=sources.map(()=>new Int16Array(length))
  // Copy the same Main blocks shown on the scope. Schedule short consecutive
  // stereo buffers without moving the engine clock or running a second synth.
  let stream, block, offset=0, next=0
  const sound=soundToggle({
    hide:true,
    start(active) {
      stream=active
      offset=next=0
    },
    stop() { stream=block=undefined },
    warn:text=>message(text,true)
  })
  $('#listen').disabled=false
  function output() {
    const {context,output}=stream
    if (!offset) block=context.createBuffer(2,1024,48000)
    for (let ch=0;ch<2;ch++) {
      const row=block.getChannelData(ch)
      for (let i=0;i<32;++i) row[offset+i]=sources[ch][i]/32768
    }
    offset+=32
    if (offset!==block.length) return
    offset=0
    if (next<context.currentTime+.005) next=context.currentTime+.055
    const node=context.createBufferSource()
    node.buffer=block
    node.connect(output)
    node.onended=()=>node.disconnect()
    node.start(next)
    next+=block.duration
  }
  let head=0
  function step() {
    if (x.advance(32)) throw new Error('Render failed')
    wave.forEach((lane,i)=>lane.set(sources[i],head))
    head=(head+32)%length
    if (stream) output()
  }
  function draw() {
    pen.clearRect(0,0,640,180)
    for (let i=0;i<2;++i) {
      const axis=45+90*i
      pen.fillStyle='#283638'
      pen.fillRect(44,axis,596,1)
      pen.beginPath()
      for (let k=0;k<length;++k) {
        const sample=wave[i][(head+k)%length]
        const y=axis - Math.max(-41,Math.min(41,sample/32))
        pen.lineTo(44+596*k/length,y)
      }
      pen.strokeStyle=i===0?'#78f3cd':'#87c7ff'
      pen.lineWidth=2.5
      pen.stroke()
    }
  }
  return {step,draw,zero(){sound.mute(); for(const lane of wave) lane.fill(0)}}
}

async function start() {
  const {x,ports,read} = await openPatch(Uint8Array.from(atob(binary),c=>c.charCodeAt(0)))
  const scope=monitor(x)
  const instruments=ports.filter(p=>p.role===1)
  let audio, view, layers, moves, differences, visible
  let previous, paint, pending
  // Publish immediately and count that block against the next clock budget.
  function commitBlock() {
    scope.step()
    pending-=32
  }
  $('#players').innerHTML=instruments.map(p=>
    `<div class="player" id="slot${p.slot}" style="--tint:${tint(p)}"><i></i>
      <span class="id">${number(p.slot+1)}</span><b>${p.label}</b><span class="notes"></span></div>`).join('')
  function status(s) {
    for (const p of instruments) {
      const row=control('slot'+p.slot), notes=[]
      const active=online(s,p.id)
      for (let src=0;src<4;++src) {
        const keys=s.held[p.slot*4+src]
        for (let n=0; n<32; ++n) if (keys & (1<<n)) notes.push(pitch(n+48))
      }
      const fed=s.routes.some(bits=>bits & (1<<p.id))
      const value=notes.join(' ') || (!active ? 'Offline' : !fed ? 'Unpatched' : s.muted ? 'Panic' : 'Rest')
      row.classList.toggle('off',!active)
      row.lastElementChild.classList.toggle('idle',!notes.length)
      if (row.lastElementChild.textContent!==value) row.lastElementChild.textContent=value
      row.title=`MIDI #${p.id} · Audio #${p.id+1} and #${p.id+2} · ${value}`
    }
    $('#clock').textContent=s.frame.toLocaleString('en-US')+' frames'
    $('#delivery').textContent=s.delivered.toLocaleString('en-US')+' deliveries'
    $('#health').textContent=`${s.drops} dropped · ${s.skips} unmatched · ${s.clips} clipped`
    scope.draw()
  }
  function refresh(s,focus) {
    const layer=layers[Number(audio)]
    visible=project(ports,s,audio,view,layer.left,layer.right)
    const group=view==='bundles'
    for (const btn of document.querySelectorAll('[data-layer]'))
      btn.setAttribute('aria-pressed',String((btn.dataset.layer==='audio')===audio))
    for (const btn of document.querySelectorAll('[data-view]'))
      btn.setAttribute('aria-pressed',String(btn.dataset.view===view))
    if (view==='banks') {
      $('#editor').innerHTML=banks(visible,ports,layer,s)
      drawCables()
      const from=layer.selected[layer.left]
      const destinations=ports.filter(p=>wired(s,from,p.id)).map(p=>p.label)
      $('#selection').textContent=ports[from].label+' → '+(destinations.join(', ') || 'Open')
      $('#help').textContent='Select an output, then tap an input to toggle a cable. Switch each bank independently.'
    } else {
      $('#editor').innerHTML=matrix(visible,ports,audio,group,s)
      $('#selection').textContent=group ? (audio?'Stereo pairs · × swaps L and R':'Two senders → one instrument') :
        'Individual '+(audio?'audio':'MIDI')+' cables'
      $('#help').textContent=group ? 'Tap an empty or half pair to fill it. Tap a full pair to clear both cables.' :
        'Tap a cell to connect or disconnect one cable. The same change appears in Banks and Bundles.'
    }
    if (focus) $(focus)?.focus({preventScroll:true})
    $('#count').textContent=s.running+' / 6'
    $('#join').disabled=s.running===6
    $('#join').textContent=s.running===6?'Nova joined':'＋ Add synth 6'
    $('#gate').disabled=!!s.muted
    $('#listen').disabled=!!s.muted
    $('#gate').textContent=s.down?'Release C3':'Hold C3'
    $('#gate').setAttribute('aria-pressed',String(!!s.down))
    $('#panic').textContent=s.muted?'Resume':'Panic'
    $('#panic').classList.toggle('resume',!!s.muted)
    $('#revision').textContent='Revision '+s.revision
    $('#cables').textContent=s.cables
    $('#moves').textContent=moves
    $('#diff').textContent=differences
    $('#diff').classList.toggle('warn',differences>0)
    status(s)
  }
  function reset(restart) {
    if (restart && x.boot()) throw new Error('Reset failed')
    scope.zero()
    pending=0
    paint=previous=performance.now()
    commitBlock()
    audio=true
    view='banks'
    layers=[{left:0,right:0,selected:[0,2]}, {left:0,right:0,selected:[6,14]}]
    moves=differences=0
    refresh(read())
    message('C3 is held on Ember. Glass sends only its left channel to Print.')
  }
  function apply(action,a,b,focus) {
    const before=read()
    const err=x.edit(action,a,b,before.revision)
    if (err) {
      message('Patch rejected. Check the current ports and try again.',true)
      refresh(read())
      return
    }
    commitBlock()
    refresh(read(),focus)
    if (action===JOIN) message('Nova joined unpatched. Its MIDI input and two audio outputs are ready.')
    else {
      const what=action===FILL?'Filled pair':action===CLEAR?'Cleared pair':action===CONNECT?'Connected':'Disconnected'
      const hot=ports[a].role===0 && (action===CLEAR || action===CUT) &&
        (before.held[ports[b].slot*4+a] || (action===CLEAR && before.held[ports[b].slot*4+a+1]))
      message(hot ? 'A held note lost its cable. Use Panic to clear it, then Resume.' :
        `${what} · ${name(ports[a],view==='bundles')} → ${name(ports[b],view==='bundles')} · Frame ${before.frame}`,!!hot)
    }
  }
  $('#join').onclick=()=>apply(JOIN,0,0)
  $('#gate').onclick=()=>{
    x.gate(!read().down)
    commitBlock()
    const s=read()
    refresh(s)
    message(s.down?'Keys A is holding C3.':'Keys A released C3.')
  }
  $('#panic').onclick=()=>{
    x.panic(!read().muted)
    scope.zero()
    commitBlock()
    const s=read()
    refresh(s)
    message(s.muted?'Panic cleared all voices. Routing remains editable.':'Resumed. Only new notes will play.')
  }
  $('#reset').onclick=()=>reset(true)
  $('.patch').onclick=event=>{
    const button=event.target.closest('button')
    if (!button || button.disabled) return
    const d=button.dataset, layer=layers[Number(audio)]
    const key=Object.keys(d)[0]
    const focus=`[data-${key}="${d[key]}"]`
    if ('patch' in d || 'to' in d) {
      const address=d.patch || layer.selected[layer.left]+'-'+d.to
      const cell=visible.cells.find(c=>c.a+'-'+c.b===address)
      if (cell?.enabled) apply(cell.op,cell.a,cell.b,focus)
      return
    }
    // A view change is synchronous. Nothing can render between these two reads.
    const before=read()
    if (d.layer) audio=d.layer==='audio'
    if (d.view) view=d.view
    if ('left' in d) layer.left=Number(d.left)
    if ('right' in d) layer.right=Number(d.right)
    if ('from' in d) layer.selected[layer.left]=Number(d.from)
    ++moves
    refresh(before,focus)
    const after=read()
    if (!before.raw.every((value,i)=>value===after.raw[i])) {
      ++differences
      refresh(after)
      message('Engine state changed during navigation.',true)
    }
  }
  const joins=evidence.cases.filter(c=>c.mode==='join')
  $('#summary').textContent=`${joins.reduce((n,c)=>n+c.layoutChecks,0).toLocaleString('en-US')} view reads with a sixth synth joining. Each four-second take matched the five-synth control across ${joins[0].deliveries} MIDI deliveries and all ${evidence.lanes.length} PCM channels. Blocks of 32 and 64 frames passed. Cutting Ember R changed only Main R.`
  $('#save').onclick=()=>{
    const a=document.createElement('a')
    a.href=URL.createObjectURL(new Blob([JSON.stringify(evidence,null,2)+'\n'],{type:'application/json'}))
    a.download='patch-views.json'
    a.click()
    setTimeout(()=>URL.revokeObjectURL(a.href),1000)
  }
  $('#loading').hidden=true
  $('#desk').hidden=false
  $('#home').hidden=location.protocol==='file:'
  reset(false)
  new ResizeObserver(drawCables).observe($('#editor'))
  // Logical sample time is authoritative. Never catch up a hidden tab in a burst.
  const reduce=matchMedia('(prefers-reduced-motion: reduce)')
  function tick(now) {
    pending+=Math.min(80,Math.max(0,now-previous))*48
    previous=now
    while (pending>=32) { scope.step(); pending-=32 }
    if (now-paint >= (reduce.matches?250:50)) { status(read()); paint=now }
    requestAnimationFrame(tick)
  }
  requestAnimationFrame(tick)
}

start().catch(error=>{
  $('#desk').hidden=true
  $('#loading').hidden=false
  $('#loading').textContent='Could not start the digital patch. '+error.message
  console.error(error)
})
