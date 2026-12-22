// Reference actions at the Pocket block boundary. Like pocket.cpp the
// renderer produces signed LE PCM on the host and never opens a device.
const fs=require('node:fs'),assert=require('node:assert/strict');
const html=fs.readFileSync('../web/index.html','utf8');
const moduleBytes=Buffer.from(html.match(/WASM="([^"]+)"/)[1],'base64');
const e=new WebAssembly.Instance(new WebAssembly.Module(moduleBytes)).exports;
e._initialize();
const notes=fs.readFileSync('out/take.txt','utf8').trim().split('\n').map(s=>s.split(' ').map(Number));
const pcm=Buffer.from(e.memory.buffer,e.pcm(),384*2);
const wav=Buffer.alloc(44+48000*12*4);
wav.write('RIFF');wav.writeUInt32LE(wav.length-8,4);wav.write('WAVEfmt ',8);
wav.writeUInt32LE(16,16);wav.writeUInt16LE(1,20);wav.writeUInt16LE(2,22);
wav.writeUInt32LE(48000,24);wav.writeUInt32LE(192000,28);
wav.writeUInt16LE(4,32);wav.writeUInt16LE(16,34);
wav.write('data',36);wav.writeUInt32LE(wav.length-44,40);
let pos=0,peak=0;
for(let frame=0;frame<48000*12;frame+=192) {
  while(pos<notes.length && notes[pos][0]<=frame){
    const [,track,n,v]=notes[pos++];
    e.sendEvent(3<<24|(16+track)<<16|n<<8|v);
  }
  e.render();
  pcm.copy(wav,44+frame*4);
  for(let i=0;i<pcm.length;i+=2)peak=Math.max(peak,Math.abs(pcm.readInt16LE(i)));
}
assert.equal(pos,notes.length);
assert.ok(peak>1000&&peak<32767);
assert.ok(wav.subarray(-48000).every(x=>x===0));
assert.ok(wav.subarray(44).equals(fs.readFileSync('out/native.pcm')),'native / WASM PCM mismatch');
fs.writeFileSync('out/performance.wav',wav);
console.log('Native and WASM Pocket PCM match: 576000 stereo frames at 48000 Hz,',notes.filter(n=>n[3]).length,'attacks, peak',peak,'final 250 ms silent');
