import { readFileSync, writeFileSync } from 'node:fs'
import { crc32 } from 'node:zlib'
import assert from 'node:assert/strict'
const path = 'build-r99/'
const mod = new WebAssembly.Module(readFileSync(path+'r99.wasm'))
const w = new WebAssembly.Instance(mod).exports
w._initialize()
const checks = readFileSync(path+'render.csv','utf8').trim().split('\n').slice(1)
const modes = {full:[2,1,86,74],simple:[2,0,86,74],flash:[1,1,86,74],synth:[0,0,86,74],dry:[2,1,86,0],dark:[2,1,18,74]}
for(const line of checks){
  const [name,block,frames,hash,peak,rms,embedded,sd,slots,stolen,drops,held] = line.split(',')
  const n=Number(block)
  assert.equal(w.configure(...modes[name]),1)
  w.play_phrase()
  const pcm = Buffer.alloc(frames*4)
  let attacks=0
  for(let f=0;f<frames;f+=n){
    const from = w.process(n)
    Buffer.from(w.memory.buffer,from,n*4).copy(pcm,4*f)
    attacks=Math.max(attacks,w.measure(0))
    if (name==='full' && n===48) assert.equal(w.measure(3),Number(f>=96000))
  }
  assert.equal(Buffer.compare(pcm,readFileSync(path+name+'.s16le')),0)
  assert.equal(crc32(pcm).toString(16).padStart(8,'0'),hash)
  assert.deepEqual([attacks,...[1,2,3,4,5].map(i=>w.measure(i))],[slots,embedded,sd,stolen,drops,held].map(Number))
  if(n===48){
    const wav=Buffer.alloc(44)
    wav.write('RIFF'); wav.writeUInt32LE(pcm.length+36,4); wav.write('WAVEfmt ',8)
    wav.writeUInt32LE(16,16); wav.writeUInt16LE(1,20); wav.writeUInt16LE(2,22)
    wav.writeUInt32LE(48000,24); wav.writeUInt32LE(192000,28); wav.writeUInt16LE(4,32)
    wav.writeUInt16LE(16,34); wav.write('data',36); wav.writeUInt32LE(pcm.length,40)
    writeFileSync(path+name+'.wav',Buffer.concat([wav,pcm]))
  }
}
assert.equal(w.configure(2,1,86,74),1)
w.key_event(2,62,110,28)
w.process(48)
w.pedal(1)
w.key_event(2,62,0,5)
w.process(48)
assert.equal(w.measure(5),1)
w.select_bank(1,0)
w.key_event(5,72,100,0)
w.process(48)
assert.equal(w.measure(0),1)  // held Reed retains SD span, new Halo gets stock bell
w.pedal(0)
w.process(48)
assert.equal(w.measure(5),1)
w.stop_all()
assert.ok(new Int16Array(w.memory.buffer,w.process(48),96).every(s=>!s))
console.log('Native ↔ WASM · all six stereo renders match at 48 and 64 frames, live gates and pedal passed')
