import fs from 'node:fs'
import assert from 'node:assert/strict'
import {createHash} from 'node:crypto'
const root=process.env.BASE||'/mnt/data/Firmware'
const read=f=>fs.readFileSync(f,'utf8')
const get=f=>read(root+'/'+f)
const json=f=>JSON.parse(get(f))
const hash=b=>createHash('sha256').update(b).digest('hex')
const golden=json('R253/golden.json').nodes
const artifacts=golden.map(n=>{
 const path=n.image.path
 assert.equal(hash(get(path)),n.image.sha256)
 const stem=path.split('/').pop().slice(0,-5)
 const bin=fs.readFileSync('build/'+stem+'.bin')
 assert.equal(bin.length,1140)
 return {stem,link:n.image.sha256,sha256:hash(bin),data:bin.toString('base64')}
})
const fixtures={nodes:json('R253/nodes.json'),profile:json('R270/profile.json'),inputs:json('R270/inputs.json'),artifacts,
 wasm:fs.readFileSync('build/player.wasm').toString('base64')}
const code=['R212/compiler.mjs','R253/images.mjs','R253/allocator.mjs','R270/admission.mjs'].map(f=>get(f).replace(/^import .*$/gm,'')).join('\n')+
 '\nconst fixtures='+JSON.stringify(fixtures)+'\n'+read('planner.mjs')
fs.writeFileSync('build/provider.mjs',code)
const {prepare}=await import('./build/provider.mjs')
const oracle=get('R213/r213/golden.txt').trim().split(/\s+/).map(Number)
for(const target of [0,1]){
 const {stem}=artifacts[target]
 const native=read('build/'+stem+'.txt').trim().split(/\s+/).map(Number)
 for(const route of [0,1]){
  const edit={target,route,pb:60000,rr:30000,pin:2}
  const plan=prepare(edit)
  assert.deepEqual(plan.allocation,golden[target])
  assert.deepEqual(plan.rows.flatMap(r=>[+(r.sink==='B'),...r.pcm]),native.slice(route*132,route*132+132))
  assert.deepEqual(plan.rows.flatMap(r=>r.pcm),oracle)
  for(const r of plan.rows)if(route)assert(json('R236/golden.json')[stem].includes('Frame '+r.first+' → '+r.sink+' · peak '+Math.max(...r.pcm.map(Math.abs))))
  const text=JSON.stringify(plan,null,2)+'\n'
  assert.equal(text,JSON.stringify(prepare(edit),null,2)+'\n')
  fs.writeFileSync('build/'+target+route+'.json',text)
  console.log(stem,plan.rows.map(r=>r.sink).join(''),hash(text),'native/WASM exact')
  for(const bad of [{pb:80001},{rr:22999},{pin:5},{route:2}])assert.throws(()=>prepare({...edit,...bad}))
 }
}
const html=read('page.html').replace('/*PROVIDER*/',()=>code+'\n'+getSound())
function getSound(){return read('sound.js')}
fs.writeFileSync('build/index.html',html)
