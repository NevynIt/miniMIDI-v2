import {compile,example} from './compiler.mjs'
import {readFileSync as read} from 'node:fs'
import assert from 'node:assert/strict'
for(const model of ['RP2040','RP2350']){
 const text=compile(read(model+'.json','utf8'))
 assert.equal(text,read(model+'.golden','utf8'))
 assert.equal(compile(text),text)
 console.log(model,'golden and round trip OK')
}
const a=example('RP2350',true)
a.performance.entries.push({id:'fx',kind:'Callable',needs:{psram:8388608,sram:1}})
const ok=JSON.stringify(a)
assert.equal(compile(compile(ok)),compile(ok))
console.log('Callable and 8 MiB boundary OK')
for(const [key,replacement,reason] of [
 ['"schema":1','"schema":2','unsupported'],['"schema":1','"schema":1,"schema":1','duplicate'],
 ['"frames":32','"frames":64','frames'],['"dma":1}', '"uart":1}', 'unknown'],
 ['"RP2350"','"foo"','target'],['"RR"','"IRQ"','kind'],['"panel"','"voice"','duplicate'],
 ['"psram":8388608','"psram":0','absent'],['"dma":16','"dma":17','board.dma'],
 ...['0','-1','1.2','532481','"1"','null','false'].map(n=>['4096',n,n.includes('.')||n==='-1'?'unsigned':'needs.sram'])
]){
 const invalid=ok.replace(key,replacement)
 assert.notEqual(invalid,ok)
 assert.throws(()=>compile(invalid),e=>{console.log('Rejected',e.message);return e.message.includes(reason)})
}
assert.throws(()=>compile('{'),/invalid JSON/)
