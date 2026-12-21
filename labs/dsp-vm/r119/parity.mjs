import {readFileSync as read} from 'node:fs'
import {crc32} from 'node:zlib'
import assert from 'node:assert/strict'
const path='build-r119/'
const w=new WebAssembly.Instance(new WebAssembly.Module(read(path+'r119.wasm'))).exports
w._initialize()
const scenarios={full:[0,64,80,0,0],lost_B:[0,64,80,2,0],lost_C:[0,64,80,4,0],
  lost_BC:[0,64,80,6,0],mute_B:[0,64,80,0,2],mute_C:[0,64,80,0,4],dry_only:[0,64,80,0,6],
  input_B:[0,64,80,2,0,1],input_C:[0,64,80,4,0,1],input_BC:[0,64,80,6,0,1],
  long:[1,64,80,0,0],voice_zero:[0,0,80,0,0],wet_zero:[0,64,0,0,0],unity:[0,127,127,0,0]}
const hashes=read(path+'stems.csv','utf8').trim().split('\n').slice(1)
const cases=new Map(hashes.map(s=>{const [key,track,hash]=s.split(',');return [key+'/'+track,hash]}))
for(const [name,settings] of Object.entries(scenarios)) {
  const offset=w.remix(...settings,0)
  assert.ok(offset,name)
  const pcm=Buffer.from(w.memory.buffer,offset,4*960000)
  if(['full','lost_C','long','input_BC'].includes(name))
    assert.equal(Buffer.compare(pcm,read(path+name.replace('lost_C','lost-c').replace('input_BC','input-bc')+'.pcm')),0,name)
  for(let n=0;n<4;n++) {
    const track=['dry','octave','echo','main'][n]
    const key=name+'/'+track,hash=cases.get(key)
    assert.ok(cases.delete(key))
    assert.equal(crc32(pcm.subarray(n*960000,(n+1)*960000)),parseInt(hash,16),name+' '+track)
  }
}
assert.equal(cases.size,0)
assert.equal(w.remix(2,0,0,0,0),0)
assert.equal(w.correction(8,96,0),0)
const hit=Buffer.from(w.memory.buffer,w.correction(7,96,5),4*16800*2)
assert.equal(Buffer.compare(hit,read(path+'hit.pcm')),0)
console.log('Native ↔ WASM · 56 PCM checks, full + lost C + lost inputs + long + Crash match byte for byte')
