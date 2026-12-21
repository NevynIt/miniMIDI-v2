// Local audition only. Build from the selected score, without touching editor state.
import { wav } from './audio.js'
import { Night } from './night-engine.js'

const get = id => document.getElementById(id)
const pick = selector => document.querySelector(selector)
const page = get('previewPage').dataset.page
const rate = 48000
const pressed = selector => pick(selector + '[aria-pressed="true"]')
const bar = document.createElement('div')
bar.id = 'soundPreview'
bar.innerHTML = '<button type="button" id="hearExample" disabled>▶ Play preview</button><output id="exampleNote">Preparing the preview…</output>'
const before = {
  comparison:'#which', voices:'#controls', spread:'nav', sweep:'#overview .tools',
  streaming:'.keys', pool:'.intro', capacity:'.intro', demos:'#menuTake', 'dsp-buffer-review':'header'
}
const anchor = pick(before[page])
// Place the preview beside the selection, outside its button group.
const parent = page==='comparison' ? anchor.parentNode : anchor
parent.after(bar)
const listen = get('hearExample')
const note = get('exampleNote')
listen.setAttribute('aria-describedby',note.id)
let render, current, tick
function stop() {
  cancelAnimationFrame(tick)
  if (current) {
    current.pause()
    URL.revokeObjectURL(current.src)
    current = null
  }
  listen.textContent = '▶ Play preview'
}
function update() {
  stop()
  const take = render?.()
  listen.disabled = !labSound.enabled || !take?.play
  if (take) note.textContent = take.label
}
get('soundToggle').addEventListener('soundchange',update)
window.addEventListener('pagehide',stop)
listen.onclick = async () => {
  if (current) return stop()
  if (!labSound.enabled || !render) return
  const take = render()
  if (!take.play) return
  let player
  try {
    const channels = take.play()
    const samples = channels[0]
    const blob = wav(channels,rate,samples instanceof Int16Array)
    player = current = labSound.media(new Audio(URL.createObjectURL(blob)))
    player.volume = 0.32
    player.onended = () => { if (current === player) stop() }
    listen.textContent = '■ Stop preview'
    await player.play()
    if (take.follow && current === player) {
      const follow = () => {
        if (current !== player) return
        take.follow(Math.floor(rate*player.currentTime))
        tick = requestAnimationFrame(follow)
      }
      follow()
    }
  } catch (e) {
    if (player && current !== player) return
    stop()
    note.textContent = 'Could not play this take. '+e.message
  }
}

// The R16, R22 and R33 reference is the same ordered set of FM voices.
// A late trial gets the complete score, with no manufactured audio glitches.
function fmTrial(fm) {
  function chord(n,parts=0) {
    const ptr = fm._score(n,parts)
    if (!ptr) throw Error('Unsupported voice count')
    return [fm.HEAP16.slice(ptr/2,ptr/2+105600)]
  }
  if (page==='comparison') {
    const menu = document.createElement('select')
    menu.setAttribute('aria-label','Use voice count from')
    for (const [i,row] of [...document.querySelectorAll('#voices .label')].entries())
      menu.add(new Option(row.textContent,i))
    menu.value = '2'
    bar.prepend(menu)
    menu.onchange = update
    get('which').addEventListener('click',update)
    return () => {
      const n = pressed('#which button').value==='oneVoiceRenderUs' ? 1 :
        Number(document.querySelectorAll('#voices .n')[menu.value].textContent)
      return {label:n+' voices · Same FM score for all five engines. Compare the chord at each limit.',
        play:()=>chord(n)}
    }
  }
  if (page==='capacity') {
    new MutationObserver(update).observe(get('headroom'),{attributes:true,attributeFilter:['data-parts']})
    return () => {
      const n = +get('headroom').dataset.parts
      return n ? {label:n+' × 12 voices · Hear the headroom test with the same summed parts and clipping as the chart.',
        play:()=>chord(36,n)} : null
    }
  }
  if (page==='pool') {
    const sounds = get('sounds')
    new MutationObserver(update).observe(sounds,{subtree:true,attributes:true,attributeFilter:['aria-pressed']})
    return () => {
      const buttons = [...sounds.querySelectorAll('button')]
      const active = buttons.map((b,i)=>b.getAttribute('aria-pressed')==='true' ? i : -1).filter(i=>i>=0)
      if (!active.length) return {label:'Load an FM entry to hear its reference.'}
      return {
        label:active.map(i=>buttons[i].getAttribute('aria-label')).join(' → ')+'. Each loaded entry plays its 160-block FM reference twice.',
        play() {
          const samples = new Int16Array(16800*active.length)
          active.forEach((id,i)=>{
            const ptr = fm._phrase(id%4)/2
            const voice = fm.HEAP16.slice(ptr,ptr+5120)
            samples.set(voice,i*16800)
            samples.set(voice,i*16800+7200)
          })
          return [samples]
        }
      }
    }
  }
  const voices = page==='voices'
  anchor.addEventListener('click',update)
  return () => {
    const n = voices ? +pressed('button[data-count]').dataset.count : parseInt(pressed('nav button').textContent)
    return {label:n+' voices · Full FM reference, including the pedal, steals and release. Timing misses stay on the chart.',
      play:()=>chord(n)}
  }
}

// R14's note and pedal cues from sampler/r14/palette.hpp. The public R76
// instruments substitute for private media. Never generate fake dropouts.
function palette(key) {
  const events = []
  const send = (block,status,a,b=0) => events.push([block*64,status,a,b,1])
  const on = (block,n,v) => send(block,144,n,v)
  const off = (block,n) => send(block,128,n)
  const select = (block,id) => send(block,192,id)
  const blocks = +get('result').dataset.blocks
  if (key==='capped1') {
    select(0,2)
    const hits = [36,42,38,42,36,36,38,46]
    hits.forEach((n,i)=>{
      if (i) off(i*125,hits[i-1])
      on(i*125,n,[112,65,58,87,72,48,119,108][i])
    })
  } else if (key==='change1') {
    select(0,0)
    on(0,60,33); off(115,60); on(140,60,34)
    send(208,176,64,127); off(208,60); on(300,60,107)
    send(390,176,64,0); off(390,60)
    select(630,3); on(630,64,85)
    select(749,0); off(749,64); on(749,65,110)
    send(895,176,74,20); off(895,65)
    select(1125,1); on(1125,75,89); off(1335,75)
    on(1575,75,97); off(1750,75)
  } else if (key==='organ1') {
    select(0,3); on(0,60,98)
  } else {
    const loose = key.startsWith('loose')
    select(0,loose ? 1 : 0)
    const keys = loose ? [75,79,82,87] : [60,64,67,72]
    for (const k of keys.slice(0,Number(key.at(-1)))) on(0,key==='octave1'?k+12:k,100)
  }
  return {events,frames:blocks*64,card:1,wet:1}
}
async function nightTrial() {
  const response = await fetch(new URL('./r76.wasm',import.meta.url))
  const night = new Night(await WebAssembly.compile(await response.arrayBuffer()))
  function play({card,wet,frames,events}) {
    night.w.boot(card,wet)
    const left = new Int16Array(frames), right = new Int16Array(frames)
    let e = 0
    for (let f=0;f<frames;f+=64) {
      while (events[e]?.[0]===f) night.w.send(...events[e++].slice(1))
      left.set(night.block(),f)
      right.set(night.right,f)
    }
    if (page==='streaming') {
      // The board stopped some test cases with held notes. Fade only the monitor.
      for (let i=0;i<960;i++) {
        left[frames-1-i] *= i/960
        right[frames-1-i] *= i/960
      }
    }
    return [left,right]
  }
  if (page==='demos') return () => ({
    label:'Night Shift · Hold a chord as Soft Keys, Reed and Halo take turns.',
    play:()=>play(JSON.parse(get('menuTake').textContent))
  })
  anchor.addEventListener('click',update)
  return () => {
    const b = pressed('.keys button')
    return {label:b.textContent+' · Original note cues on the Night Shift demo instruments. The meters show the actual SD gaps.',
      play:()=>play(palette(b.value))}
  }
}

// Sonify the actual ordered 48 kHz writes, including the peer's 96-frame offset.
// The sweep measured controls, so the plucked line and the delay are illustrative.
function sweep() {
  const overview = get('overview')
  const scrub = overview.querySelector('input')
  const data = overview.trials
  const menu = document.createElement('select')
  menu.setAttribute('aria-label','Control example')
  for (const name of ['Sweep','Colour in a block','Pulse order','Jump to bar 9']) menu.add(new Option(name))
  bar.prepend(menu)
  menu.onchange = update
  anchor.addEventListener('click',()=>{ menu.selectedIndex=0; update() })
  get('detail').querySelector('.tools').addEventListener('click',()=>{ menu.selectedIndex=1; update() })
  scrub.addEventListener('input',stop)
  overview.addEventListener('pointerdown',e => {
    if (!bar.contains(e.target)) stop()
  })
  return () => {
    const run = pressed('button[data-run]').dataset.run
    const rows = data[run]
    const offset = run.endsWith('B') ? 96 : 0
    const width = pressed('button[data-size]').dataset.size
    if (menu.selectedIndex === 1) return {
      label:width+' frames · Block cell, timed step, then glide. The same 400 frames play 120× slower as pitch.',
      play:()=>[controlNotes(data[width],120,3,x=>x/4000)]
    }
    if (menu.selectedIndex === 2) return {
      label:'Pulse first, then Glass first. Each control frame lasts 10 ms here. Listen for the initial zero.',
      play:()=>[controlNotes(data.pulse,480,2,x=>Math.max(0,x-25550)/350)]
    }
    if (menu.selectedIndex === 3) return {
      label:'D3 at bar 9. Play through the score to the right, then jump past the switch and stay centred.',
      play() {
        const channels=[new Float32Array(2*rate),new Float32Array(2*rate)]
        for (const [k,trial] of [data.straightA,data.jumpA].entries()) {
          const [,colour,echo,pan]=trial.at(-1), angle=(pan+10000)*Math.PI/40000
          const out=new Float32Array(rate)
          for (let i=0;i<rate;i++) {
            const phase=2*Math.PI*146.83*i/rate
            const tone=Math.sin(phase+colour/1600*Math.sin(2*phase))
            const tail=i>=10800?out[i-10800]*echo/10000:0
            out[i]=(tone*.35*Math.exp(-i/6500)+tail)*Math.min(1,(rate-i-1)/960)
            channels[0][i+k*rate]=out[i]*Math.cos(angle)
            channels[1][i+k*rate]=out[i]*Math.sin(angle)
          }
        }
        return channels
      }
    }
    return {
      label:'A plucked line follows the plotted colour, feedback and stereo pan. '+
        (run.startsWith('takeover') ? 'Listen for the knob cutting in.' : 'The score plays without the knob.'),
      follow(frame) {
        scrub.value = Math.min(408000,288000+frame-offset)
        scrub.oninput()
      },
      play() {
        const left = new Float32Array(120000), right = new Float32Array(left.length)
        const delay = new Float32Array(10800)
        let phase=0, step=0, colour=0, feedback=0, pan=0, row=0
        for (let i=0;i<left.length;i++) {
          while (row<rows.length && rows[row][0]<=288000+i) {
            const [,c,e,p] = rows[row++]
            colour=c/4800
            feedback=e/10000
            pan=(p+10000)*Math.PI/40000
          }
          const age=i%14400
          if (!age) {
            const key = [50,57,62,65,69,72,69,65,62][i/14400]
            step=2*Math.PI*440*2**((key-69)/12)/rate
            phase=0
          }
          const dry=Math.sin(phase+colour*2.5*Math.sin(2*phase))
          phase+=step
          const tap=i%delay.length
          const x=dry*0.32*Math.min(1,age/120)*Math.exp(-age/5400)+delay[tap]*feedback
          delay[tap]=x
          const fade=Math.min(1,(left.length-1-i)/960)
          left[i]=x*Math.cos(pan)*fade
          right[i]=x*Math.sin(pan)*fade
        }
        return [left,right]
      }
    }
  }
}

function controlNotes(rows,stretch,count,normalise) {
  const length=rows.length*stretch
  const pcm=new Float32Array(length*count)
  for (let c=0;c<count;c++) {
    let phase=0
    for (let i=0;i<length;i++) {
      const value=normalise(rows[Math.floor(i/stretch)][1+c])
      phase+=2*Math.PI*146.83*2**(value*1.5)/rate
      pcm[c*length+i]=0.28*Math.sin(phase)*Math.min(1,i/96,(length-i-1)/960)
    }
  }
  return pcm
}

function review() {
  const input = pick('#controls input')
  get('controls').addEventListener('input',update)
  get('controls').addEventListener('click',update)
  return () => ({
    label:input.value+' voices · Hear one 4,096-sample sine shared across the chord, with a 9,600-frame echo.',
    play() {
      const table = Float32Array.from({length:4096},(_,i)=>Math.sin(i*Math.PI/2048))
      const mix = new Float32Array(rate*2)
      const keys = [48,55,60,64,67,71,74,76,79,83,86,88,91,95,98,100]
      keys.slice(0,+input.value).forEach((key,i)=>{
        const step = 4096*440*2**((key-69)/12)/rate
        for (let j=0;j<48000;j++) {
          const index = i*1200+j
          const sample = table[Math.floor(j*step)%4096] * Math.exp(-j/10000) * 0.085
          mix[index]+=sample
          mix[index+9600]+=sample*0.44
        }
      })
      return [mix]
    }
  })
}

try {
  if (page==='sweep') render=sweep()
  else if (page==='streaming' || page==='demos') render=await nightTrial()
  else if (page==='dsp-buffer-review') render=review()
  else {
    const {default:init} = await import('./preview-fm.js')
    render=fmTrial(await init())
  }
  update()
} catch (error) {
  note.textContent = 'Preview unavailable. '+error.message
}
