import {instruments} from '../build/r116/input/labs/lua-runtime/r118/client.mjs'
import {connectMidi,requestPorts} from './midi.mjs'
import {Fixture,Inspector,connectControls,parameters} from './transport.mjs'
import {monitor,paintAudio} from './monitor.mjs'

async function openStage() {
  const $=selector=>document.querySelector(selector)
  const all=selector=>Array.from(document.querySelectorAll(selector))
  const put=(element,value)=>{
    if (typeof element==='string') element=$(element)
    if (element.textContent!==String(value)) element.textContent=value
  }
  const pressed=(el,b)=>{
    if (el.getAttribute('aria-pressed')!==String(!!b)) el.setAttribute('aria-pressed',String(!!b))
  }
  const notice=(message,warning=false)=>{
    put('#notice',message)
    $('#notice').classList.toggle('warn',warning)
  }
  const warn=message=>notice(message,true)
  const apc=$('apc-key-25')
  const pages=['MIDI','Audio','Mixer','Scenes','Steps','Kit','Voice','Files','FX','Macros','Edit','32 steps','Pages','Name']
  const hints=[
    'Tap a pad to patch a player to a strip. Shift + pad inspects the route.',
    'Tap a pad to route a part to an output. X and Y return to Main.',
    'Inspect a cable with a pad. Use the first three scene buttons to monitor a bus.',
    'Launch a clip with a pad, or a full row with a scene button.',
    'Select a beat, then hold a step and play a note.',
    'Choose a kit on the top row. Try the four red pads at bottom left for kick dynamics.',
    'The top row selects a part. Turn K1 for Tone or tap a pad on row three.',
    'Set slots live in this player’s memory. They disappear when this page closes.',
    'Select a part and a port, then choose the source and destination effects.',
    'Capture on row two. Recall on row one. Use the bottom row for tempo.',
    'Select an action, then a step or pattern.',
    'Choose a part across the top. The other four rows show 32 steps.',
    'Tap a lit pad to change pages. Tap Shift again to go back.',
    'Enter a name on the pads. Use OK to save or ESC to cancel.'
  ]
  const colors=['#ff8186','#ffab68','#71edc6','#c09aff','#76c5ff','#ff93cd','#f4d45c','#61dbe4']
  const local=new Fixture(await StagePlayer(),false)
  const alpha=new Fixture(await StagePlayer())
  let mode='local', source='local', remote='simulation'
  let link,inspector,data,midi,serial,ports
  let selected=2,gesture,waiting=false,polling=false,polled=0
  let desired,modelHeld=false,holdUntil,clock=performance.now()
  let samples,peak=0,wet=0,offline=false,deviceTurn=0
  const received=new Map()
  const owner=()=>source==='local'?local:source==='simulation' && link?alpha:null
  const contacts=()=>source==='usb'?midi?.contacts:link?.contacts
  const audio=monitor({
    source:owner,warn,
    wake:e=>!!e.target.closest?.('apc-key-25,#quick,#hold,#race,#params,.rooms'),
    changed:enabled=>{
      if (!enabled && source==='usb') release()
    }
  })
  const strips=instruments.map((name,i)=>{
    const b=document.createElement('button')
    b.style.setProperty('--track',colors[i])
    b.textContent=name
    b.dataset.strip=i
    b.append(document.createElement('i'))
    b.onclick=()=>{
      if (mode==='follow') go('edit')
      selected=i
      gesture=null
      notice(name+' selected here. The APC keeps its focus.')
      paint()
    }
    $('#strips').append(b)
    return b
  })
  const sliders=parameters.map((key,i)=>{
    const row=document.createElement('label')
    const name=['Tone','Volume','Pan','Send X','Send Y'][i]
    const slider=document.createElement('input')
    slider.type='range'
    slider.min=0
    slider.max=127
    slider.dataset.field=key
    slider.setAttribute('aria-label',name)
    const value=document.createElement('output')
    row.append(name,slider,value)
    $('#params').append(row)
    const begin=()=>{
      if (gesture?.slider!==slider && data)
        gesture={slider,track:selected,base:data.head.revision,view:inspector}
    }
    slider.onpointerdown=begin
    slider.oninput=()=>{
      begin()
      row.classList.add('pending')
      slider.setAttribute('aria-valuetext',slider.value+' requested, '+value.textContent+' applied')
    }
    slider.onchange=()=>{
      const edit=gesture
      gesture=null
      if (edit?.view===inspector && edit?.track===selected) commit(key,+slider.value,edit)
    }
    slider.onpointercancel=slider.onblur=()=>{
      if (gesture?.slider===slider) { gesture=null; paint() }
    }
    return {key,row,slider,value}
  })
  const ticks=Array.from({length:32},()=>$('#ticks').appendChild(document.createElement('i')))
  const boards=['Alpha','Bravo','Charlie','Delta'].map(name=>{
    const cell=document.createElement('div')
    const label=document.createElement('span')
    const value=document.createElement('strong')
    label.textContent=name
    cell.append(label,value)
    $('#boards').append(cell)
    return {label,value}
  })
  if (location.protocol==='file:') {
    $('#save').hidden=$('#home').hidden=true
    $('.brand').href='#help'
    $('.brand').onclick=()=>{ $('#help').open=true }
    $('.brand').setAttribute('aria-label','miniMIDI playing guide')
  }
  function blackout() {
    received.clear()
    apc.clearLeds()
  }
  function lamp(bytes) {
    const [s,n,v]=bytes
    if (received.get(n)!==s*256+v) {
      apc.receive(apc.ports.feedback,bytes)
      received.set(n,s*256+v)
    }
  }
  function feedbackFrame() {
    if (link) for (const packet of link.lamps()) lamp(packet)
  }
  function release() {
    apc.releaseAll()
    const missed=contacts()?.release()
    if (missed) warn('Some releases could not be delivered. Check held notes on Alpha.')
  }
  function endView() {
    release()
    audio.sound.mute()
    inspector?.close()
    link?.close()
    link=inspector=data=gesture=desired=samples=undefined
    peak=wet=0
    polling=waiting=false
    blackout()
  }
  function disconnectUSB() {
    deviceTurn++
    const missed=midi?.close()
    void serial?.close()
    midi=serial=undefined
    if (missed) warn('A port was lost. Check held keys on Alpha.')
  }
  function startView() {
    offline=false
    if (source!=='usb') link=ownerFor(source).attach({lag:source==='simulation'?2:0})
    const controls=link || serial
    if (controls) inspector=new Inspector(controls)
    feedbackFrame()
    void refresh()
  }
  function ownerFor(type) { return type==='local'?local:alpha }
  function go(next,target=remote) {
    const dest=next==='local'?'local':target
    if (dest!==source) {
      endView()
      if (source==='usb') disconnectUSB()
      source=dest
      remote=target
      startView()
    } else if (mode!==next) {
      release()
      gesture=null
    }
    mode=next
    document.body.dataset.mode=mode
    if (mode==='follow') selected=owner()?.read().focus??selected
    notice(mode==='local'?'Local player selected. Tap a key or try 8 bars.':
      mode==='edit'?'Select any strip. Only a control change writes to Alpha.':
      source==='simulation'?'Try Hold D4, then Race Tone to see a stale edit.':'Check the selected Alpha ports and returned lamps.',source==='usb')
    paint()
  }
  function fault(view) {
    if (view!==inspector) return
    view.close()
    inspector=data=gesture=desired=undefined
    polling=waiting=false
    if (source==='usb') {
      void serial?.close()
      serial=undefined
      setupStatus()
      put('#deviceMessage','Musical readback unavailable. Check R118 support and reconnect.')
    }
    warn('Readback lost. Reconnect to check the applied value. No edit was retried.')
    paint()
  }
  async function refresh() {
    if (polling || waiting || !inspector || document.hidden) return
    const view=inspector
    polling=true
    polled=performance.now()
    try {
      const current=await view.poll()
      if (view!==inspector || !current) return
      if (!data && serial && source==='usb')
        problem('Musical link verified · Alpha generation '+current.head.boot+'.')
      data=current
      if (desired && current.head.block>=desired.when) {
        const {graph}=current
        if (graph.at===desired.when && graph.status==='applied')
          notice('Echo change applied at block '+graph.at+' · graph r'+graph.revision+'.')
        else warn('Echo request '+graph.status+'. Showing the active graph.')
        desired=null
      }
      paint()
    } catch { fault(view) }
    finally { if (view===inspector) polling=false }
  }
  async function commit(field,value,edit,race=false) {
    if (!inspector || waiting || edit.view!==inspector) return
    const view=inspector
    waiting=true
    notice('Waiting for '+instruments[edit.track]+' · '+field+' '+value+'…')
    paint()
    try {
      const reply=await view.set(edit.track,field,value,edit.base)
      if (view!==inspector) return
      data=reply.data
      const now=data?.strips[edit.track]
      if (!now) warn('The set changed during readback. Refreshing…')
      else if (reply.status==='stale' || reply.status==='conflict')
        warn((race?'APC K1 won. ':'')+'Stale edit rejected. '+now.name+' '+field+' is '+now[field]+' · r'+now.revision+'. Try a fresh move.')
      else if (reply.status!=='applied') warn('Edit blocked · '+reply.status+'.')
      else notice(now.name+' · '+field+' '+now[field]+' confirmed · r'+now.revision+'.')
    } catch { fault(view) }
    finally { if (view===inspector) { waiting=false; paint() } }
  }
  async function room(next) {
    if (!inspector || !data || waiting || desired) return
    const view=inspector
    waiting=true
    paint()
    try {
      const reply=await view.place(next,data.graph)
      if (view!==inspector) return
      data=reply.data
      if (['waiting','ready'].includes(reply.status)) {
        desired={when:reply.when}
        notice('Echo requested for block '+reply.when+'. Waiting for confirmation.')
      } else warn('Echo request · '+reply.status+'. Check the current return.')
    } catch { fault(view) }
    finally { if (view===inspector) { waiting=false; paint() } }
  }
  function send(port,bytes) {
    if (mode==='edit' || offline) return false
    if (source==='usb' && !audio.sound.enabled) {
      warn('Choose Enable sound to send MIDI. Alpha uses its own output.')
      return false
    }
    try {
      const ok=contacts()?.input(port,bytes)
      if (port===1 && bytes[0]===144 && bytes[1]===81) audio.sound.mute()
      if (port===1) polled=0
      return ok
    } catch {
      lostMidi(midi?.close())
      return false
    }
  }
  apc.addEventListener('midioutput',({detail})=>{
    send(detail.portId===apc.ports.panel?1:0,detail.bytes)
    feedbackFrame()
  })
  function press(n,shift=false) {
    if (shift) send(1,[144,98,127])
    send(1,[144,n,127])
    send(1,[128,n,0])
    if (shift) send(1,[128,98,0])
    feedbackFrame()
    paint()
  }
  function selectPage(page) {
    if (!owner() || owner().read().page===page) return
    if (owner().read().page!==12) press(98)
    press(32+page)
  }
  all('[data-mode]').forEach(b=>b.onclick=()=>go(b.dataset.mode))
  all('[data-room]').forEach(b=>b.onclick=()=>room(+b.dataset.room))
  $('#pages').onclick=()=>press(98)
  $('#kit').onclick=()=>selectPage(5)
  $('#voice').onclick=()=>selectPage(6)
  $('#groove').onclick=()=>press(91)
  $('#show').onclick=()=>press(93,true)
  $('#panic').onclick=()=>{
    press(81,true)
    release()
    if (source==='simulation') lift()
    warn(source==='usb'?'Panic requested. Check Alpha.':'Panic latched. Release all controls and press Play.')
  }
  function lift() {
    holdUntil=undefined
    alpha.apc.release()
    modelHeld=false
  }
  $('#hold').onclick=()=>{
    if (modelHeld) lift()
    else {
      alpha.apc.input(0,[176,64,127])
      alpha.apc.input(0,[144,62,92])
      modelHeld=true
      holdUntil=alpha.read().block+80
    }
    paint()
  }
  $('#race').onclick=()=>{
    const strip=data.strips[selected]
    const edit={view:inspector,base:strip.revision,track:selected}
    alpha.apc.input(1,[176,48,strip.tone>124?127:1])
    commit('tone',strip.tone>100?strip.tone-20:strip.tone+20,edit,true)
  }
  $('#drop').onclick=()=>{
    if (offline) {
      startView()
      notice('Reconnected. Reading the running set and all lamp states.')
    } else {
      endView()
      offline=true
      warn('Browser detached. The simulated APC and clock continue.')
    }
    paint()
  }

  function setupStatus() {
    put('#linkStatus',remote==='simulation'?'Alpha is simulated. No device is open.':
      'USB · MIDI '+(midi?'connected':'off')+' · musical controls '+(serial?'connected':'off'))
    $('#unlink').disabled=!(midi || serial)
    $('#serial').disabled=!!serial
    $('#find').disabled=$('#connect').disabled=!!midi
  }
  $('#connection').onclick=()=>{
    setupStatus()
    put('#deviceMessage','')
    $('#setup').showModal()
  }
  $('#done').onclick=()=>$('#setup').close()
  $('#setup').onclose=()=>{
    deviceTurn++
    ports=null
    $('#pull').checked=false
    $('#ports').hidden=true
  }
  $('#simulate').onclick=()=>{
    go('follow','simulation')
    if (offline) $('#drop').click()
    $('#setup').close()
  }
  $('#unlink').onclick=()=>{
    endView()
    disconnectUSB()
    setupStatus()
    offline=true
    warn('USB disconnected. Reconnect or choose a destination.')
    paint()
  }
  const problem=text=>put('#deviceMessage',text)
  function lostMidi(missed) {
    midi=undefined
    blackout()
    setupStatus()
    warn('MIDI connection lost.'+(missed?' Some releases were undeliverable. Check Alpha.':' Choose ports again to play.'))
    paint()
  }
  $('#find').onclick=async()=>{
    const operation=++deviceTurn
    try {
      const access=await requestPorts()
      if (operation!==deviceTurn) return
      ports=access
      for (const id of ['keys','panel','returns']) {
        const input=id==='returns'
        const select=$('#'+id)
        select.replaceChildren(new Option(input?'No lamp input':'Choose output',''))
        for (const p of (input?ports.inputs:ports.outputs).values()) {
          if (p.state==='connected' && /minimidi|mM_(MIDI|LEDS|SYNTH)/i.test(p.name))
            select.add(new Option(p.name,p.id))
        }
      }
      $('#ports').hidden=false
      problem($('#keys').length<3?'Two named miniMIDI outputs are required.':'Check cable names. No notes have been sent.')
    } catch { if (operation===deviceTurn) problem('MIDI unavailable or permission declined. Try a secure Chromium page.') }
  }
  $('#connect').onclick=async()=>{
    const operation=++deviceTurn
    try {
      if ($('#pull').checked && !$('#returns').value)
        return problem('Choose Panel input 1 before requesting lamp frames.')
      const next=await connectMidi({
        keys:ports.outputs.get($('#keys').value),panel:ports.outputs.get($('#panel').value),
        returns:ports.inputs.get($('#returns').value),
        pull:$('#pull').checked,onClear:blackout,
        onLamp:bytes=>{ if (midi===next && source==='usb' && !document.hidden) lamp(bytes) },
        onLoss:missed=>{ if (midi===next) lostMidi(missed) }
      })
      if (operation!==deviceTurn) { next.close(); return }
      midi=next
      go('follow','usb')
      offline=false
      $('#ports').hidden=true
      setupStatus()
      problem('MIDI connected. Only incoming messages light the pads.')
      paint()
    } catch { if (operation===deviceTurn) problem('Select two distinct, connected miniMIDI outputs.') }
  }
  $('#serial').onclick=async()=>{
    const operation=++deviceTurn
    try {
      const next=await connectControls()
      if (operation!==deviceTurn) { await next.close(); return }
      serial=next
      if (source==='usb') {
        offline=false
        inspector=new Inspector(serial)
        polling=waiting=false
        void refresh()
      }
      go('edit','usb')
      setupStatus()
      problem('Serial opened. Checking the musical protocol…')
    } catch {
      if (operation===deviceTurn) problem('Controls unavailable. Check Alpha, browser support and permission.')
    }
  }

  function paint() {
    const device=source==='usb', sim=source==='simulation'
    const state=owner()?.read(), head=data?.head, graph=data?.graph
    const blocked=offline || mode==='edit' || (device && !midi)
    const panicked=state?.panic??head?.panic
    const playing=state?.playing??head?.playing
    const editingAllowed=mode!=='follow' && data && !waiting && !offline && !panicked && !state?.showing
    const canPlay=!blocked && (!device || audio.sound.enabled)
    const page=state?.page
    const name=state?instruments[state.focus]:null
    document.documentElement.style.setProperty('--active',sim?'var(--gold)':device?'var(--blue)':'var(--mint)')
    all('[data-mode]').forEach(b=>pressed(b,b.dataset.mode===mode))
    put('#badge',sim?'Simulated Alpha'+(offline?' · offline':''):device?'USB Alpha'+(!midi && !serial?' · offline':''):'Local · WASM')
    put('#guide',mode==='local'?'Play this browser’s own instrument. Enable sound, then try the keys or 8 bars.':
      mode==='edit'?'Inspect any strip while the APC keeps playing. The keyboard here is read-only.':
      device?'MIDI drives Alpha directly. Only the device can confirm lamps and playback.':
      'The APC and this page share a panel. Both keybeds start on Reed with separate pedals.')
    apc.inert=blocked
    put('#page',state?pages[page]:offline?'Disconnected':'APC panel')
    put('#focus',name?'APC · '+name:'')
    $('#readOnly').hidden=!blocked
    put('#readOnly',offline?'Link closed':mode==='edit'?'Read-only mirror':'Connect MIDI to play')
    $('#quick').hidden=blocked
    for (const id of ['kit','voice']) $('#'+id).hidden=device
    for (const button of all('#quick button')) button.disabled=!canPlay
    $('#show').disabled=!canPlay || !!playing || !!panicked
    $('#show').hidden=device && !head
    put('#groove',state?.showing?'Playing':playing?'Pause':playing==null?'Play / pause':'Play')
    $('#groove').disabled=!canPlay || !!state?.showing
    put('#transport',state || head ? (panicked?'Panic':state?.showing?'8 bars':state?.recording?'Recording':playing?'Playing':'Stopped')+
      ' · '+(state?.bpm??head?.bpm)+' BPM'+(state?' · '+(state.step+1)+'/32':''):'Clock unknown')
    ticks.forEach((b,i)=>b.classList.toggle('on',!!playing && i===state?.step))
    put('#hint',offline?'No old events or lights are kept. Rejoin to receive the current set.':
      device && !midi?'Use Alpha connection to choose MIDI ports. Editing by serial does not require the keyboard.':
      device?'No browser monitor. Mute lifts this page’s keys. Use the actual player to stop shared playback.':
      panicked?'Panic is latched. Release all controls and press Play.':
      state?.showing?'Eight bars · '+state.hits+' total sample hits. Use the APC Stop button to finish early.':
      mode==='edit'?'The panel mirrors returned lights. Choose Follow Alpha to send keys and operate the panel.':hints[page])
    $('.experiment').hidden=!sim
    put('#hold',modelHeld?'Lift pedal':'Hold D4')
    pressed($('#hold'),modelHeld)
    $('#hold').disabled=offline || !!panicked || !!state?.showing
    if (mode==='follow' && state) selected=state.focus
    const same=state?.page===6 && state.bank===3 && state.focus===selected
    $('#race').disabled=!same || waiting || !data || !!state?.showing || !!panicked
    put('#hand',offline?'The simulated player stays connected.':
      (modelHeld?'D4 · pedal down':'APC pedal up')+' · '+(same?'K1 and Tone share a value.':'Match the Voice strip to race K1.'))
    put('#drop',offline?'Reconnect':'Drop link')
    put('#lamps',device && !received.size?'No lamps returned':received.size+'/55 '+(source==='local'?'local lamps':'lamps returned'))
    put('#revision',data?'Applied r'+head.revision:'No readback')
    strips.forEach((b,i)=>{
      const s=data?.strips[i]
      b.disabled=!data || waiting
      b.title=s?s.name+' · volume '+s.volume+(s.mute?' · muted':''):'No strip data'
      b.style.setProperty('--vol',s?(s.mute?0:s.volume*100/127)+'%':'0%')
      pressed(b,i===selected)
    })
    const strip=data?.strips[selected]
    $('.editor').style.setProperty('--selected',colors[selected])
    put('#instrument',instruments[selected])
    put('#location',!strip?'Unavailable':source==='local'?'Browser · WASM':'Alpha · strip '+(selected+1))
    for (const {key,row,slider,value} of sliders) {
      slider.disabled=!editingAllowed
      put(value,strip?strip[key]:'—')
      if (slider!==gesture?.slider) {
        row.classList.remove('pending')
        slider.removeAttribute('aria-valuetext')
        const n=String(strip?.[key]??0)
        if (slider.value!==n) slider.value=n
      }
    }
    const available=!!graph?.boots[2]
    const echo=graph && (graph.eligible & 4)?graph.room:2
    put('#room',available?'Charlie · g'+graph.revision:device && !graph?'Unknown':'Unavailable')
    for (const b of all('[data-room]')) {
      b.disabled=!editingAllowed || !available || !!desired
      pressed(b,!!graph && +b.dataset.room===echo)
    }
    put('#reason',offline?'Reconnect for the current placement.':
      device && !graph?'Connect R118 controls for committed strip and effect values.':
      mode==='follow'?'Select a strip to edit it without moving the APC focus.':
      source==='local'?'X and Y run in the browser. Choose Edit a strip for Alpha’s Charlie return.':
      !available?'Charlie is unavailable. Alpha keeps its own mix.':
      desired?'Scheduled for block '+desired.when+'. Waiting for readback.':
      echo===2?'Alpha mixes dry. Choose a room to send the mix to Charlie.':
      (echo?'187.5 + 375':'125 + 250')+' ms taps · '+(sim?'wet peak '+wet:'Charlie return active'))
    const health=source==='local'?['Browser','Offline','Offline','Offline']:
      !graph?Array(4).fill('Unknown'):['Voices + mix','Octave','Echo','Compute'].map((role,i)=>
        !graph.boots[i]?'Offline':graph.fault & (1<<i)?'Fault':!i || graph.eligible & (1<<i)?role:'Ready')
    boards.forEach(({label,value},i)=>{
      put(value,health[i])
      label.classList.toggle('ready',!!graph?.boots[i] && !(graph.fault & (1<<i)))
      value.title=graph?.boots[i]?'Generation '+graph.boots[i]:'No reported generation'
    })
    put('#time',data?(source==='local'?'Local':data.rtt.toFixed(1)+' ms RTT')+' · s'+head.session:'No readback')
    put('#path',device?'Device · unmeasured':offline?'Disconnected':
      (sim?'3 ms model · ':'48 kHz · ')+(audio.sound.active?audio.lead+' ms queued':'muted'))
    put('#meter',device?'External':peak?Math.round(20*Math.log10(peak/32768))+' dBFS':'Silent')
  }
  function pump() {
    const t=performance.now()
    const n=Math.min(64,Math.floor(t-clock))
    if (n<1) return
    clock=t-clock>64?t:clock+n
    // Time on Alpha advances even when the observer leaves. Background
    // timer throttling can slow this offline model. Do not replay a backlog.
    if (holdUntil!=null && alpha.read().block>=holdUntil) {
      alpha.apc.input(0,[128,62,0])
      holdUntil=undefined
    }
    const visible=owner()
    if (visible!==alpha && (modelHeld || alpha.read().block>0)) alpha.render(n)
    if (visible) {
      samples=visible.render(n)
      const now=visible.read()
      peak=Math.max(peak,now.peak)
      wet=Math.max(wet,now.wet)
      if (now.panic || (!now.keyPedal && holdUntil==null && modelHeld && visible===alpha)) {
        if (now.panic) audio.sound.mute()
        if (visible===alpha) lift()
      }
      audio.feed(visible,samples)
    }
    if (!document.hidden && source==='usb') midi?.poll(t)
    if (t-polled>(source==='usb'?650:230)) void refresh()
  }
  let last=0
  function frame(t) {
    if (t-last>55) {
      last=t
      feedbackFrame()
      paintAudio($('#scope'),samples,!!peak)
      paint()
      peak=0
      wet=0
    }
    requestAnimationFrame(frame)
  }
  document.addEventListener('visibilitychange',()=>{
    if (document.hidden) {
      release()
      if (source==='usb') blackout()
    }
    else polled=0
  })
  window.addEventListener('blur',release)
  window.addEventListener('pagehide',()=>{
    endView()
    disconnectUSB()
    offline=true
  })
  window.addEventListener('pageshow',e=>{
    if (!e.persisted) return
    if (source!=='usb') startView()
    paint()
  })
  $('#listen').disabled=false
  $('#loading').hidden=true
  $('#desk').hidden=false
  startView()
  go('local')
  setInterval(pump,10)
  requestAnimationFrame(frame)
}
openStage().catch(error=>{
  document.querySelector('#loading').textContent='APC Live could not load. Check WebAssembly support.'
  console.error(error)
})
