import {connect} from './client.mjs'
import {attack,clock} from './ports.js'
import {phrase, scheduled} from './phrase.js'
import {sequencer} from './sequencer.js'
import {padKeys,applyLevel,levelWrite} from './protocol.mjs'

// R10 voice ownership and triangle timbre. Compute 512 local samples on
// demand. No audio destination, sample stream, device or media permission.
export class Synth {
  voices=[]
  level=60
  epoch=-1
  update(state) {
    if (!state || state.paused) this.voices=[]
    if (!state) { this.epoch=-1; return }
    if (this.epoch!==state.epoch) {
      this.level=state.level
      this.epoch=state.epoch
    }
    const live=new Set(state.peers.map(p=>p.gen))
    this.voices=this.voices.filter(v=>v.via.every(g=>live.has(g)))
  }
  midi({to,bytes,via},now=clock()) {
    if (to==='gain') {
      this.level=applyLevel(this.level,bytes)
      return levelWrite(this.level)
    }
    const [status,key,velocity]=bytes
    const channel=status&15
    const matches=v=>v.key===key && v.channel===channel && String(v.via)===String(via)
    if (attack(bytes)) {
      if (this.voices.length>=24) return
      this.voices.push({key,channel,velocity,via,start:now,frequency:440*2**((key-69)/12)})
    } else {
      const i=this.voices.findIndex(matches)
      if (i>=0) this.voices.splice(i,1)
    }
    const pad=padKeys.indexOf(key)
    if (pad>=0) return [0x96,pad,this.voices.some(v=>v.key===key && String(v.via)===String(via))?21:0]
  }
  render(samples,now=clock()) {
    samples.fill(0)
    for (const voice of this.voices) {
      const elapsed=Math.max(0,now-voice.start)*.001
      const gain=voice.velocity/127*.035*this.level/100
      for (let i=0;i<samples.length;i++) {
        const t=elapsed+i/48000, phase=(t*voice.frequency)%1
        samples[i]+=gain*Math.min(1,t/.008)*(4*Math.abs(phase-.5)-1)
      }
    }
  }
}

export function workstation(error, occupied) {
  const $=id=>document.getElementById(id)
  let end=0, seqReady=false, soundReady=false
  const synth=new Synth()
  const processor=connect('synth',{
    state(state) { soundReady=!state.paused; synth.update(state); paint() },
    offline() { soundReady=false; synth.update(null); paint() },
    midi(frame) {
      const reply=synth.midi(frame)
      requestPaint()
      return reply
    },
    rejected:occupied, error
  })
  const seq=connect('sequencer',{
    state(state) { setReady(!state.paused) },
    offline() { setReady(false) },
    midi(frame) { return through.midi(frame).bytes },
    rejected:occupied, error
  })
  const through=sequencer(events=>seq.send(events))
  function setReady(enabled) {
    seqReady=enabled
    if (!enabled) end=0
    through.update(null,enabled)
    paint()
  }
  const samples=new Float32Array(512)
  const canvas=$('wave'),ctx=canvas.getContext('2d')
  let timer
  function requestPaint() {
    timer ??= requestAnimationFrame(()=>{timer=undefined;paint()})
  }
  function paint() {
    const now=clock()
    synth.render(samples,now)
    let peak=0
    ctx.clearRect(0,0,canvas.width,canvas.height)
    ctx.strokeStyle='#b8adff'
    ctx.lineWidth=2
    ctx.beginPath()
    for (let i=0;i<samples.length;i++) {
      ctx.lineTo(i,canvas.height*(.5-samples[i]*4))
      peak=Math.max(peak,Math.abs(samples[i]))
    }
    ctx.stroke()
    $('voices').textContent=synth.voices.length+' held'
    $('peak').textContent='Peak '+peak.toFixed(4)
    $('loop').disabled=!seqReady || !soundReady || end>now
    $('loop').textContent=end>now ? 'Running · '+Math.ceil((end-now)/1000)+' s' : 'Run 8 s'
    if (end>now || synth.voices.length) requestPaint()
  }
  $('loop').onclick=()=>{
    const start=clock()+50
    seq.send([0,2000,4000,6000].flatMap(offset=>scheduled(phrase,start+offset)))
    end=start+8000
    paint()
  }
  return {
    join(){seq.join();processor.join();paint()},
    leave(){seq.leave();processor.leave();cancelAnimationFrame(timer)}
  }
}
