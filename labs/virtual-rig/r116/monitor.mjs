import {soundToggle} from '../web/three/sound.js'

// Schedule only the selected player's actual stereo samples. Releasing a
// monitor destroys the entire queued output before another owner may play.
export function monitor({source,wake,warn,changed}) {
  let live, next=0, lead=0
  const sound=soundToggle({
    options:{sampleRate:48000},hide:true,warn,changed,wake,
    canStart:()=>!!source(),
    start(session) {
      live=session
      session.output.gain.value=.67
      next=0
    },
    stop() { live=undefined; lead=0 }
  })
  return {
    sound,
    get lead(){ return Math.round(lead*1000) },
    feed(owner,samples) {
      if (!live || owner!==source() || !live.current()) return
      const {context,output}=live
      const frames=samples.length/2, now=context.currentTime
      if (next<now+.002) next=now+.018
      if (next>now+.085) return
      const buffer=context.createBuffer(2,frames,48000)
      for (let ch=0;ch<2;ch++) {
        const channel=buffer.getChannelData(ch)
        for(let i=0;i<frames;i++) channel[i]=samples[2*i+ch]/32768
      }
      const node=context.createBufferSource()
      node.buffer=buffer
      node.connect(output)
      node.onended=()=>node.disconnect()
      node.start(next)
      lead=next-now
      next+=buffer.duration
    }
  }
}

export function paintAudio(canvas,pcm,active) {
  const ctx=canvas.getContext('2d')
  ctx.clearRect(0,0,canvas.width,canvas.height)
  for (let c=0;c<2;c++) {
    ctx.strokeStyle=active?(c?'#85bbf5':'#78f3cd'):'#50616b'
    ctx.lineWidth=2
    ctx.beginPath()
    for (let i=0;i<canvas.width;i++) {
      const index=pcm?.length ? c+2*Math.floor(i*pcm.length/(2*canvas.width)) : 0
      const value=pcm?.[index]??0
      ctx.lineTo(i,14+28*c-13*Math.tanh(value/5300))
    }
    ctx.stroke()
  }
}
