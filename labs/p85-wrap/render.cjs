// Feed a timed performance to the actual packed Pocket renderer, without a
// device or audio driver. Write the stereo take only when a filename is given.
const fs=require('node:fs');
const assert=require('node:assert/strict');
require('./wrap.js');
const html=fs.readFileSync('web/index.html','utf8');
const binary=Buffer.from(html.match(/WASM="([^"]+)"/)[1],'base64');
const e=new WebAssembly.Instance(new WebAssembly.Module(binary)).exports;
e._initialize();
const rate=48000, frames=192, pcm=Buffer.from(e.memory.buffer,e.pcm(),frames*4);
const bars=5, blocks=(bars*2000+2000)/4;
const wav=Buffer.alloc(44+blocks*pcm.length);
wav.write('RIFF');wav.writeUInt32LE(wav.length-8,4);wav.write('WAVEfmt ',8);
wav.writeUInt32LE(16,16);wav.writeUInt16LE(1,20);wav.writeUInt16LE(2,22);
wav.writeUInt32LE(rate,24);wav.writeUInt32LE(rate*4,28);
wav.writeUInt16LE(4,32);wav.writeUInt16LE(16,34);
wav.write('data',36);wav.writeUInt32LE(wav.length-44,40);
const peaks=Array(bars+1).fill(0);
let ms=0,attacks=0;
const w=new PianoWrap({first:21,count:88,pedals:2,modifier:67,sustain:64},
  (kind,t,n,v)=>{
    if (kind!=='note') return;
    if(v) attacks++;
    e.sendEvent(3<<24|(16+t)<<16|n<<8|v);
  },()=>ms);
const down=(n,v=88)=>w.input(144,n,v),up=n=>w.input(128,n,0);
const tap=n=>{down(n);up(n);};
const harmony=[[48,64,67,72],[45,60,64,69],[41,60,65,69],[43,62,67,71],[48,60,64,67]];
w.modifier(true);
tap(23);tap(96);tap(99);
tap(102);tap(103);
w.modifier(false);
for(let b=0;b<blocks;b++) {
  ms=b*4;
  const bar=Math.floor(ms/2000), phase=ms%2000;
  if (bar<bars) {
    if (!phase) {
      if(bar===2){w.modifier(true);tap(105);w.modifier(false);}
      if(bar===4) {w.modifier(true);tap(96);tap(103);tap(105);w.modifier(false);}
      harmony[bar].forEach((n,i)=>down(n,i?78:94));
    }
    if (phase===1840) harmony[bar].forEach(up);
    if (phase===1000 && bar<4) {
      up(harmony[bar][0]);down(harmony[bar][0]+12,70);
    }
    if (phase===1760 && bar<4) up(harmony[bar][0]+12);
  } else if (!phase) w.reset();
  w.advance();
  e.render();
  pcm.copy(wav,44+b*pcm.length);
  for(let i=0;i<pcm.length;i+=2)
    peaks[bar]=Math.max(peaks[bar],Math.abs(pcm.readInt16LE(i)));
}
assert.equal(w.notes.size,0);
assert.ok(peaks.slice(0,bars).every(x=>x>200 && x<32767));
assert.ok(wav.subarray(-48000).every(x=>x===0));
console.log('Pocket stereo · 12 s ·',attacks,'attacks · 2 s peaks',peaks,'· final 250 ms silent');
if(process.argv[2]) fs.writeFileSync(process.argv[2],wav);
