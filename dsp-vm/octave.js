;(() => {
  'use strict'
  const $ = id => document.getElementById(id)
  const rows = [...document.querySelectorAll('.track')]
  const hitButtons = [...document.querySelectorAll('[data-hit]')]
  const gapButtons = [...document.querySelectorAll('[data-fault]')]
  const rate = 48000, seconds = 5, samples = 2*rate*seconds, hitLength = 16800
  let engine, tracks, strikes, chosen = 2, gap = 0, mute = 0, solo = 0
  let ctx, playing, hitSource, start = 0, offset = 0, loop = false, animation, adjusted
  function fail(error) {
    $('error').hidden = false
    $('error').textContent = 'Could not play this take. ' + error.message
  }
  function mark(button,enabled) { button.setAttribute('aria-pressed',String(enabled)) }
  function monitor() {
    ctx ||= new AudioContext()
    if (ctx.state === 'suspended') ctx.resume().catch(fail)
    return window.labSound.output(ctx)
  }
  function clock() {
    if (!playing) return offset
    const elapsed = Math.max(0,ctx.currentTime-start)
    return loop ? elapsed%seconds : Math.min(seconds,elapsed)
  }
  function cursor() {
    const t = clock()
    $('clock').textContent = t.toFixed(2)+' s'
    $('seek').value = Math.round(t*1000)
    $('seek').setAttribute('aria-valuetext',t.toFixed(2)+' seconds')
    $('lanes').style.setProperty('--cursor',100*t/seconds+'%')
  }
  function animate() {
    cursor()
    if (playing) animation = requestAnimationFrame(animate)
  }
  // Fade a replaced source for only 4 ms. Its replacement keeps the same
  // musical position. The lab-wide mute remains downstream and immediate.
  function retire(source) {
    if (!source) return
    const now = ctx.currentTime
    source.node.onended = null
    source.level.gain.cancelScheduledValues(now)
    source.level.gain.setValueAtTime(source.level.gain.value,now)
    source.level.gain.linearRampToValueAtTime(0,now+.004)
    source.node.stop(now+.005)
  }
  function pause() {
    offset = clock()
    cancelAnimationFrame(animation)
    retire(playing)
    playing = null
    $('play').textContent = '▶ Play take'
    cursor()
  }
  function playPCM(pcm,channels,at,repeat,fadeIn) {
    const bus = monitor()
    const node = ctx.createBufferSource(), level = ctx.createGain()
    const buffer = ctx.createBuffer(channels,pcm.length/channels,rate)
    for (let ch=0;ch<channels;ch++) {
      const dst = buffer.getChannelData(ch)
      for (let i=0;i<dst.length;i++) dst[i] = pcm[channels*i+ch]/32768
    }
    node.buffer = buffer
    node.loop = repeat
    const now = ctx.currentTime
    level.gain.setValueAtTime(fadeIn ? 0 : .7,now)
    if (fadeIn) level.gain.linearRampToValueAtTime(.7,now+.004)
    node.connect(level).connect(bus)
    node.start(now,at)
    return {node,level,now}
  }
  function play(at) {
    retire(hitSource)
    hitSource = null
    const previous = playing
    if (at>=seconds) at = 0
    try {
      playing = playPCM(tracks[3],2,at,loop,!!previous)
    } catch (error) { fail(error); return }
    retire(previous)
    start = playing.now-at
    playing.node.onended = () => {
      playing = null
      cancelAnimationFrame(animation)
      offset = seconds
      $('play').textContent = '▶ Play take'
      cursor()
    }
    $('play').textContent = 'Ⅱ Pause'
    cancelAnimationFrame(animation)
    animate()
  }
  function seek(t) {
    offset = Math.max(0,Math.min(seconds,t))
    if (playing && offset>=seconds && !loop) {
      pause()
      offset = seconds
    }
    if (playing) play(offset)
    else cursor()
  }
  // Min and max of both channels. A thin baseline keeps legitimate zero
  // distinct from the explicitly marked missing return interval.
  function waveform(canvas,pcm,colour,scale) {
    const ratio = Math.min(2,window.devicePixelRatio || 1)
    const w = canvas.width = Math.round(canvas.clientWidth*ratio)
    const h = canvas.height = Math.round(canvas.clientHeight*ratio)
    if (!w || !h) return
    const g = canvas.getContext('2d')
    const center = h/2
    g.fillStyle = '#36444b'
    g.fillRect(0,center,w,1)
    const gain = center*.93/scale
    g.fillStyle = colour
    for (let x=0;x<w;x++) {
      const end = Math.floor((x+1)*pcm.length/w)
      let low=0, high=0
      for (let i=Math.floor(x*pcm.length/w);i<end;i++) {
        low=Math.min(low,pcm[i]); high=Math.max(high,pcm[i])
      }
      if (high>low) g.fillRect(x,center-gain*high,1,Math.max(1,gain*(high-low)))
    }
  }
  function plot() {
    rows.forEach((row,i) => {
      waveform(row.querySelector('canvas'),tracks[i],getComputedStyle(row).getPropertyValue('--color'),
               [6600,4800,2300,10600][i])
    })
    waveform($('hitWave'),strikes[chosen],['#89edc4','#b8a2ff','#e1e9fa','#ffbf78'][chosen],13500)
  }
  function mix() {
    const voice = +$('voice').value, wet = +$('wet').value
    const mask = solo ? 7^solo : mute
    const ptr = engine.remix(+$('room').value,voice,wet,gap,mask,+$('where').value)
    if (!ptr) throw Error('The digital mix failed its checks.')
    tracks = rows.map((row,i) => {
      const part = +row.dataset.part
      row.querySelector('.scope').classList.toggle('gap',!!(gap&(part||7)))
      if (part) {
        mark(row.querySelector('.solo'),solo===part)
        mark(row.querySelector('.mute'),!!(mute&part))
      }
      return new Int16Array(engine.memory.buffer,ptr+i*samples*2,samples)
    })
    for (const id of ['voice','wet'])
      document.querySelector('output[for="'+id+'"]').value = $(id).value
    gapButtons.forEach(b => mark(b,+b.dataset.fault===gap))
    const missing = {2:'Bravo',4:'Charlie',6:'Both returns'}[gap]
    $('status').textContent = missing ? missing+' out from 2.25 to 2.75 s · 500 blocks' :
      'No dropout · All returns aligned'
    const delay = +$('room').value ? '2.9375' : '2.875'
    const recovery = {2:'Bravo waits for the next new note at 3.375 s.',
      4:'Charlie starts a fresh echo at '+delay+' s.',
      6:'The first echo returns at '+delay+' s. Bravo waits for the new note at 3.375 s.'}
    $('explain').textContent = !gap ? 'Solo and mute affect what you hear. The send keeps feeding Charlie.' :
      +$('where').value ? recovery[gap] : 'The workers keep playing. The mix rejoins the same chord at 2.75 s.'
    let peak = 0
    for (let i=0;i<samples;i++) peak = Math.max(peak,Math.abs(tracks[3][i]))
    $('peak').textContent = peak ? (20*Math.log10(peak/32768)).toFixed(1)+' dBFS' : 'Silent'
    $('meter').textContent = solo ? 'Solo · '+({1:'Alpha',2:'Bravo',4:'Charlie'})[solo] :
      '48 frames / block · 0 clips'
    if (playing) play(clock())
    plot()
  }
  function updateHit() {
    const ptr = engine.correction($('kit').selectedIndex,96,+$('tune').value)
    if (!ptr) throw Error('Drum reconstruction failed.')
    strikes = hitButtons.map((b,i) => new Int16Array(engine.memory.buffer,ptr+i*hitLength*2,hitLength))
    hitButtons.forEach(b => mark(b,+b.dataset.hit===chosen))
    let max = 0, end = 0
    for (let n=0;n<hitLength;n++) {
      max = Math.max(max,Math.abs(strikes[2][n]-strikes[3][n]))
      if (strikes[chosen][n]) end=n
    }
    $('check').textContent = hitButtons[chosen].textContent+' · '+Math.round(end*1000/rate)+' ms · '+
      (max ? 'Peak error '+max : 'Exact reconstruction')
  }
  function bind() {
    $('play').onclick = () => playing ? pause() : play(offset)
    $('restart').onclick = () => seek(0)
    $('loop').onclick = () => {
      const t=clock()
      mark($('loop'),loop=!loop)
      if (playing) play(t)
    }
    $('seek').oninput = () => seek(+$('seek').value/1000)
    $('jump').onclick = () => seek(2)
    for (const row of rows) {
      const scope=row.querySelector('.scope'),part=+row.dataset.part
      scope.onclick = e => seek((e.clientX-scope.getBoundingClientRect().left)*seconds/scope.clientWidth)
      if (!part) continue
      row.querySelector('.solo').onclick = () => {
        solo=solo===part ? 0 : part
        mute &= ~part
        mix()
      }
      row.querySelector('.mute').onclick = () => {
        mute ^= part
        if (solo===part) solo=0
        mix()
      }
    }
    for (const b of gapButtons) b.onclick = () => { gap=+b.dataset.fault; mix() }
    $('room').onchange = mix
    $('where').onchange = () => { if (!gap) gap=6; mix() }
    for (const id of ['voice','wet']) $(id).oninput = () => {
      cancelAnimationFrame(adjusted)
      adjusted=requestAnimationFrame(mix)
    }
    $('reset').onclick = () => {
      gap=mute=solo=0
      $('voice').value=64; $('wet').value=80; $('room').value=0; $('where').value=0
      mix()
    }
    for (const id of ['kit','tune']) $(id).onchange = () => { updateHit(); plot() }
    for (const b of hitButtons) b.onclick = () => {
      pause()
      chosen=+b.dataset.hit
      updateHit()
      plot()
      retire(hitSource)
      try {
        hitSource=playPCM(strikes[chosen],1,0,false,false)
        hitSource.node.onended=()=>{hitSource=null}
      } catch (error) { fail(error) }
    }
    new ResizeObserver(plot).observe($('lanes'))
    window.addEventListener('pagehide',() => {
      pause()
      retire(hitSource)
      hitSource=null
    })
  }
  try {
    const bytes=Uint8Array.from(atob($('engine').textContent),c=>c.charCodeAt(0))
    engine=new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports
    engine._initialize()
    updateHit()
    mix()
    bind()
    cursor()
    document.querySelector('main').inert=false
  } catch (error) { fail(error) }
})()
