// Device lifetime and page lifetime differ. No contact cleanup is performed
// here on a simulated tab close. Only the MIDI bytes sent by the client count.
export class Device {
  constructor(module,worker=true) {
    this.core=module
    module._init(+worker)
  }
  write(port,bytes,apc=false) {
    return !!this.core._packet(port,...bytes,+apc)
  }
  detach(apc=false) { this.core._detach(+apc) }
  state() { return JSON.parse(this.core.UTF8ToString(this.core._inspect())) }
  clearMeter() { this.core._clearMeter() }
  advance(blocks,consume) {
    while(blocks>0) {
      const n=Math.min(blocks,64)
      const start=this.core._render(n)/2
      consume?.(this.core.HEAP16.subarray(start,start+n*96))
      blocks-=n
    }
  }
  // An operator at the simulated endpoint. These are never browser sends.
  toggleBand() {
    this.write(1,[144,91,127])
    this.write(1,[128,91,0])
  }
}

export const phraseKeys=[62,65,69,72]
export const kickPads=[16,17,24,25]
export const pitch=n=>({62:'D4',65:'F4',69:'A4',72:'C5'})[n]
export const note=(n,v)=>[v?144:128,n,v]
export const pedal=v=>[176,64,v?127:0]
export const encoder=delta=>[176,55,delta>0?1:127]

// Elapsed milliseconds at 48 frames/ms. Enter Drums from MIDI, then return
// to MIDI before the Reed phrase. No Shift chord, Play, clock or global reset.
export function score() {
  const events=[]
  const tap=(ms,n)=>events.push([ms,1,note(n,127)],[ms+16,1,note(n,0)])
  tap(0,98)
  tap(60,37)
  kickPads.forEach((pad,i)=>tap(120+i*400,pad))
  tap(1720,98)
  tap(1780,32)
  phraseKeys.forEach((n,i)=>{
    const start=1840+i*250
    events.push([start,0,note(n,[52,72,88,103][i])],[start+160,0,note(n,0)])
  })
  return events
}
