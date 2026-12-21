import { readFileSync, writeFileSync } from 'node:fs'
import { createHash } from 'node:crypto'
import assert from 'node:assert/strict'
const dir = new URL('../build-r76/',import.meta.url)
const load = name => readFileSync(new URL(name,dir))
const { instance:{exports:w} } = await WebAssembly.instantiate(load('r76.wasm'))
w._initialize()
const all=JSON.parse(load('results/events.json'))
const rows=load('results/render.csv').toString().trim().split('\n')
const columns=rows.shift().split(',')
const hashes=[]
for(const [i,take] of all.entries()){
  const row=Object.fromEntries(rows[i].split(',').map((v,j)=>[columns[j],v]))
  assert.equal(row.score,take.name)
  const pcm=load(take.name+'.pcm')
  assert.equal(w.boot(take.card,take.wet),+(take.card<2))
  let j=0
  for(let f=0;f<take.frames;f+=64){
    while(take.events[j]?.[0]===f) w.send(...take.events[j++].slice(1))
    const ref=pcm.subarray(f*2,f*2+128)
    const l=w.render(),r=w.right()
    for(const a of [l,r]) assert.ok(Buffer.from(w.memory.buffer,a,128).equals(ref),take.name+' @ '+f)
  }
  const m=new Uint32Array(w.memory.buffer,w.inspect(),20)
  assert.equal(m[6]+m[2]+m[3]+m[4]+m[5],0)
  for(const [index,key] of ['preloadBytes','tailBytes','together','steals','cuts','fallbacks','errors','starved','clips','attacks'].entries())
    assert.equal(m[index+7],+row[key],take.name+' '+key)
  const hash=createHash('sha256').update(pcm).digest('hex')
  if(take.name==='night') assert.equal(hash,'104d387fbc025ba55ab19858d317c6deb0e2fc9a0259c2eaac3f149ce7d84625')
  hashes.push(hash+'  '+take.name+'.pcm')
}
writeFileSync(new URL('results/pcm.sha256',dir),hashes.join('\n')+'\n')
console.log('Native ↔ WASM ·',all.length,'takes ·',all.reduce((a,t)=>a+t.frames,0),'stereo frames and meters match')
