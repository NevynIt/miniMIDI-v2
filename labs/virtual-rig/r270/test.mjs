import assert from 'node:assert/strict'
import {readFileSync} from 'node:fs'
import {assess} from './admission.mjs'
const read=f=>JSON.parse(readFileSync(f+'.json'))
const inputs=read('inputs'),profile=read('profile')
for(const n of inputs.nodes){
 const p={...profile,node:n.id,image:n.hash}
 const r=assess(inputs,p)
 assert.equal(r.accepted,true)
 assert.equal(r.strict,false)
 assert.deepEqual(r.jobs,{bus:3000,panel:23000,voice:53000})
 assert.equal(r.requiredFrames,136)
 assert.equal(r.period,100000)
 console.log(n.id,n.hash,n.observed,n.cap,'synthetic PASS, strict unqualified')
}
for(const [path,value,expected] of [
 ['cores.1.pb',80000,true],['cores.1.pb',80001,'period'],
 ['cores.1.pb',53000,true],['cores.1.pb',52999,'PB'],
 ['cores.0.rr',22999,'RR'],['jobs.bus.self',null,'bus bound'],
 ['jobs.voice.calls.bus',0,'multiplicity'],['jobs.voice.calls',{},'closure'],
 ['jobs.bus.memory','bounded','SRAM'],['jobs.voice.memory','flash','memory'],
 ['cores.0.irq',undefined,'interference'],['cores.1.contention',null,'contention'],
 ['service.leadFrames',136,true],['service.leadFrames',135,'lead'],
 ['service.deferrals',2,'lead'],['service.waitFrames',-1,'waitFrames'],
 ['hz',119999999,'period'],['frames',64,'clock'],['events',5,'events'],
 ['image','stale','image'],['mode','physical','synthetic'],
 ['jobs.voice.self',4294967295,'inclusive']
]){
 const p=structuredClone(profile),keys=path.split('.'),key=keys.pop()
 keys.reduce((o,k)=>o[k],p)[key]=value
 const r=assess(inputs,JSON.parse(JSON.stringify(p)))
 assert(!r.strict&&!r.physical)
 if(expected===true)assert(r.accepted)
 else assert(!r.accepted&&r.error.includes(expected),JSON.stringify(r))
 console.log(path,value,r.error||'PASS')
}
