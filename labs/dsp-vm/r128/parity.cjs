const fs=require('node:fs')
const assert=require('node:assert/strict')
const page=fs.readFileSync('dist/pulse.html','utf8')
const moduleData=Buffer.from(page.match(/id="wasm">([^<]+)<\/script>/)[1],'base64')
const w=new WebAssembly.Instance(new WebAssembly.Module(moduleData)).exports
w._initialize()
assert.equal(w.init(),1)
assert.equal(w.delta(),127*256+14)
const bytes=Buffer.from(w.memory.buffer)
const crc32=b=>{
  let crc=-1
  for(const x of b){
    crc^=x
    for(let i=0;i<8;i++)crc=(crc>>>1)^(-(crc&1)&0xedb88320)
  }
  return ((~crc)>>>0).toString(16).padStart(8,'0')
}
for(let mode=0;mode<4;mode++){
  w.panel(mode,112)
  for(const kind of [1,2]){
    assert.equal(w.start_take(kind),1)
    w.route(1,kind===2?1:0)
    const blocks=[]
    for(let i=0;i<(kind===1?250:200);i++){
      const p=w.process()
      blocks.push(Buffer.from(bytes.subarray(p,p+3840)))
    }
    const pcm=Buffer.concat(blocks)
    const name=kind===1?'R99':'reed'
    const row=fs.readFileSync('r128/results/render.csv','utf8').split('\n').find(x=>x.startsWith(name+',stage,'+mode+','))
    assert.equal(crc32(pcm),row.split(',')[3])
    if(kind===2)assert(pcm.equals(fs.readFileSync('build-r128/mode'+mode+'.pcm')))
    assert.equal(w.count(2),0)
    assert.equal(w.count(0),0)
    console.log(name,mode,crc32(pcm),pcm.length/4,'stereo frames')
  }
}
w.start_take(0)
w.route(0,1)
for(let i=0;i<300;i++){
  if(i===20)w.panel(1,127)
  if(i===40)w.drum(0,100)
  if(i===60)w.write_depth(60,125)
  if(i===80)w.drum(1,125)
  if(i===100)w.delta()
  if(i===130)w.panel(0,127)
  w.process()
  assert.equal(w.count(0),3)
  assert.equal(w.count(1),3)
}
w.panic()
assert.equal(w.count(0),0)
console.log('Held voices: 3, total Reed attacks: 3 across 6 seconds with all three writers')
