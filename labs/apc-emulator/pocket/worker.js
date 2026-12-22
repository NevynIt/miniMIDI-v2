class InstrumentProcessor extends AudioWorkletProcessor {
  constructor({processorOptions:{module}}) {
    super();
    const e=this.e=new WebAssembly.Instance(module).exports;
    e._initialize();
    this.pcm=new Int16Array(e.memory.buffer,e.pcm(),384);
    this.lamps=new Uint8Array(e.memory.buffer,e.lights(),248);
    this.pos=384;this.n=0;this.peak=0;
    this.port.onmessage=({data})=>{
      if(typeof data==='number')e.sendEvent(data);
      else if(data instanceof Int16Array && data.length<=960000){
        new Int16Array(e.memory.buffer,e.bank(),data.length).set(data);
        e.loaded(data.length);
      }
    };
  }
  process(inputs,outputs) {
    const [l,r]=outputs[0];
    for(let i=0;i<l.length;++i){
      if(this.pos===384){
        const s=this.e.render();this.pos=0;
        this.peak=Math.max(this.peak,s&65535);
        if(this.n++%10===0){
          this.port.postMessage([s&0xffff0000|this.peak,this.lamps]);
          this.peak=0;
        }
      }
      l[i]=this.pcm[this.pos++]/32768;
      r[i]=this.pcm[this.pos++]/32768;
    }
    return true;
  }
}
registerProcessor('pocket',InstrumentProcessor);
