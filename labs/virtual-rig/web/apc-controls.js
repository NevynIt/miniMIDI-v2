// Adapt the APC lab's page factories to the live SharedWorker patch and to
// snapshots sent by the active Sequencer editor. Only one pad map receives
// an event. Play mode owns the percussion pads and scene launch buttons.
import './surfaces/markings.js'
import * as model from './model.js'

const padColor = [5,9,13,38]
const modes = ['Patchbay','Steps','Patterns','Mixer','Sends']
const emptyTracks = model.inputs.slice(2).map((name,t)=>({
  defaultPitch:[36,38,42,50,36,60,55,72][t],
  name, slot:0, pending:-1, step:-1, mute:false, swing:0, transpose:0,
  slots:Array(8).fill(0), steps:Array(16).fill(null), takes:Array(16).fill(0)
}))

export function createApcControls(apc, {post,perform,message}) {
  const original = Array.from(apc.shadowRoot.querySelectorAll('button'),b=>[b,b.title,b.ariaLabel])
  const labels = window.labelSurface(apc)
  const extra = document.querySelector('#labels')
  window.apcPrinting.mount(apc,extra,document.querySelector('#pad-print'))
  extra.addEventListener('change',()=>{ if (surface) labels(surface.view(),extra.checked) })
  const controls = document.querySelectorAll('[data-mode]')
  const info = document.querySelector('#surfaceInfo')
  const flash = new Map()
  let surface, rig, score
  apc.ports = {keybed:'keys',panel:'panel',feedback:'lights'}
  apc.addEventListener('midioutput',({detail:{portId,cable,bytes,time}})=>{
    if (surface) surface.input(portId,bytes,time)
    else perform({type:'apc',input:cable,bytes,due:time})
    document.querySelector('#apcNote').textContent = (cable ? 'Panel ' : 'Keys ') +
      bytes.map(n=>n.toString(16).padStart(2,'0')).join(' ').toUpperCase()
  })
  // Cancel an unfinished pad gesture before the device emits its release.
  apc.addEventListener('keydown',e=>{ if (e.code==='Escape') surface?.release() },true)
  document.addEventListener('focusout',e=>{ if (e.target===apc) surface?.release() },true)
  apc.shadowRoot.addEventListener('pointercancel',e=>{
    const pad = e.target.closest('.pad')
    if (pad) surface?.cancelPad(+pad.dataset.note)
  },true)
  function light(note,on) {
    if (!surface) apc.receive('lights',[on ? 0x96 : 0x93,note,on ? 3 : note<32 ? padColor[note%4] : 0])
  }
  function clear() {
    for (const timer of flash.values()) clearTimeout(timer)
    flash.clear()
    apc.clearLeds()
  }
  function refresh() {
    if (surface) return surface.refresh()
    const lamps = [[91,rig.playing],[93,rig.recording], ...rig.strips.map((s,i)=>[64+i,s.mute])]
    for (const [note,on] of lamps) apc.receive('lights',[144,note,+on])
  }

  function read() {
    const state = score ?? {tracks:emptyTracks,recorder:-1,bpm:112,playing:rig.playing}
    return window.ApcBridge.rigView(rig,state,model)
  }

  function edit(a) {
    if (!score) { message('Open Sequencer to edit patterns and takes.'); return false }
    const edit = {type:'scoreEdit',score:rig.score,action:a}
    if (a.type==='transport' && a.op==='record') perform(edit)
    else post(edit)
    if (a.type==='tempo') score.bpm = a.bpm
    if (a.type==='mix') Object.assign(score.tracks[a.track],a)
    if (a.type==='step' && a.id && a.pitch>=0) {
      const note = score.tracks[a.track].steps[a.step]
      if (note?.id===a.id) Object.assign(note,a)
    }
    return true
  }
  function dispatch(a) {
    if (a.type==='transport' && ['play','stop'].includes(a.op)) {
      perform({type:'transport',op:a.op})
      return true
    }
    return window.ApcBridge.rigDispatch(rig,a,m=>{
      if (m.type==='apc') perform(m)
      else {
        if (m.type==='input') m.on = a.on
        post(m)
        // One drag emits a burst of relative CCs in one JavaScript turn.
        if (m.type==='master') rig.master = m.value
        if (m.type==='channel' && ['level','pan'].includes(m.key)) rig.strips[m.row][m.key] = m.value
      }
      return true
    },edit)
  }
  function draw(view) {
    labels(view,extra.checked)
    const mode = view.titles[view.index]
    for (const b of controls) b.setAttribute('aria-pressed',String(b.dataset.mode===mode))
    info.firstElementChild.textContent = view.lead + ' · ' + view.sub
    info.lastElementChild.textContent = mode==='Patchbay' ?
      'Tap a row and player intersection to change its MIDI cable. Use 1–5 or 6–10 to change rows.' :
      !score && ['Steps','Patterns','Lanes'].includes(mode) ? 'Open Sequencer to see and edit its tracks.' : view.help
  }
  function choose(mode) {
    release()
    const playing = mode==='Play'
    info.hidden = playing
    document.querySelector('.controllerinfo').hidden = !playing
    if (playing) {
      if (surface) {
        surface.dispose()
        labels(surface.view(),false)
        for (const [b,title,label] of original) { b.title = title; b.ariaLabel = label }
        surface = null
        post({type:'subscribe',active:false})
        score = null
      }
      clear()
      for (const b of controls) b.setAttribute('aria-pressed',String(b.dataset.mode==='Play'))
      for (let i=0;i<32;i++) light(i,false)
      refresh()
    } else {
      if (!surface) {
        clear()
        const pages = window.ApcPages
        surface = window.ApcSurface.create({
          pages:[pages.patch,[pages.steps,pages.lanes],pages.patterns,pages.mixer,pages.sends],
          read,dispatch,change:draw,ports:apc.ports,feedback:(id,bytes)=>apc.receive(id,bytes)
        })
        post({type:'subscribe',active:true})
      }
      const index = mode==='Lanes' ? 1 : modes.indexOf(mode)
      surface.select(index,index===1 && surface.view().titles[1]!==mode)
    }
    apc.focus({preventScroll:true})
  }
  new ResizeObserver(()=>{ if (surface) labels(surface.view(),extra.checked) }).observe(apc)
  for (const b of controls) b.onclick = ()=>choose(b.dataset.mode)
  function release() {
    surface?.release()
    apc.releaseAll()
  }
  return {
    update(next) {
      if (rig?.score!==next.score) score = null
      const init = !rig
      rig = next
      if (init) choose('Play')
      else refresh()
    },
    snapshot(m) {
      if (!surface || m.score!==rig.score) return
      score = m.view
      surface.refresh()
    },
    light,release,
    panic() {
      release()
      if (surface) surface.refresh(true)
      else { clear(); for (let i=0;i<32;i++) light(i,false) }
    },
    trace(m) {
      if (surface || m.direct || m.input<2 || (m.bytes[0]&240)!==144 || !m.bytes[2]) return
      const note = 30 + m.input
      light(note,true)
      clearTimeout(flash.get(note))
      flash.set(note,setTimeout(()=>light(note,false),100))
    }
  }
}
