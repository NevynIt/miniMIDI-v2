function render({steps,bpm,notes}){
  const x=new WebAssembly.Instance(module).exports
  x._initialize()
  check(x.openProject(0)&&x.command(0,1),'Player start failed')
  const ticket=x.connectPort(101)
  const unit=48000*15/bpm
  const queue=[]
  for(const [step,tick,pitch,velocity,gate] of notes){
    const t=Math.round((step+tick/6)*unit)
    queue.push([t,144,pitch,velocity],[Math.min(Math.round(steps*unit),
      t+Math.round(Math.max(1,gate)*unit/6)),128,pitch,0])
  }
  queue.sort((a,b)=>a[0]-b[0]||a[1]-b[1])
  const pcm=new Int16Array(2*(Math.ceil(steps*unit)+12000))
  const mem=new Int16Array(x.memory.buffer)
  let peak=0,pos=0,k=0
  while(pos<pcm.length/2){
    while(queue[k]?.[0]===pos){
      const [,s,n,v]=queue[k++]
      check(x.midi(101,ticket,s,n,v),'Player rejected event')
    }
    const count=Math.min(32,pcm.length/2-pos,(queue[k]?.[0]??Infinity)-pos)
    const at=x.renderBlock(count)/2
    for(let i=0;i<2*count;i++){
      const sample=mem[at+i]
      pcm[pos*2+i]=sample
      peak=Math.max(peak,Math.abs(sample))
    }
    pos+=count
  }
  return {pcm,peak,unit}
}
