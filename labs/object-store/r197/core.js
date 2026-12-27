function parse(b){
  const magic=String.fromCharCode(...b.slice(0,4))
  const tr=magic==='USER'
  check((tr?b.length===160780:magic==='RUSE'&&b.length===169092)
    && new DataView(b.buffer,b.byteOffset).getUint32(4,true)===b.length)
  const base=740,settings=base+(tr?896:256)
  const [end,start,rate,dir]=b.slice(settings,settings+4)
  check(end<32 && !start && rate===3 && !dir && b[52]>=40 && b[52]<=240,
    'Only forward patterns from step 1 at standard rate are supported.')
  const notes=[]
  for(let i=0;i<=end;i++){
    const o=base+i*(tr?28:8)
    const mask=b[o+(tr?0:2)]
    check(mask<=63)
    for(let j=0;j<6;j++)if(mask&(1<<j)){
      const a=tr?o+4+4*j:o
      const pitch=b[a],gate=b[a+1]&127,tick=tr?b[a+2]:j,v=b[a+3]
      check(pitch<=127&&v<=127&&tick<6&&gate<=96)
      if(v)notes.push([i,tick,pitch,v,gate])
    }
  }
  return {label:tr?'Tracks · Synth 1':'Rhythm · block 0',steps:end+1,bpm:b[52],notes}
}
function check(ok,msg='Unrecognised or damaged project. No change made.'){
  if(!ok) throw Error(msg)
}
const enc=s=>new TextEncoder().encode(s), dec=b=>new TextDecoder().decode(b)
const model=b=>parse(b).label.split(' ')[0]
const table=Uint32Array.from({length:256},(_,x)=>{
  for(let i=0;i<8;i++)x=x>>>1^(x&1?0xedb88320:0)
  return x
})
function crc(b){
  let x=-1
  for(const a of b)x=x>>>8^table[(x^a)&255]
  return ~x>>>0
}
// R161 MMP1, store originals independently from the editable projection.
function bundle(phrase,assets={}){
  const files={...assets,'phrase.json':enc(JSON.stringify(phrase))}
  const chunks=Object.entries(files)
  check(chunks.length<=20)
  const b=new Uint8Array(1024+chunks.reduce((n,[,v])=>n+v.length,0))
  const put=(o,n)=>new DataView(b.buffer).setUint32(o,n,true)
  b.set(enc('MMP1'));put(4,b.length);put(8,1);put(12,chunks.length)
  let pos=1024
  chunks.forEach(([name,v],i)=>{
    const a=16+48*i
    check(/^[A-Za-z0-9_-][A-Za-z0-9_.-]{0,34}$/.test(name)&&v.length)
    b.set(enc(name),a);put(a+36,pos);put(a+40,v.length);put(a+44,crc(v))
    b.set(v,pos);pos+=v.length
  })
  put(1020,crc(b.subarray(0,1020)))
  return b
}
function unpack(b){
  const get=o=>new DataView(b.buffer,b.byteOffset,b.length).getUint32(o,true)
  check(dec(b.slice(0,4))==='MMP1'&&get(4)===b.length&&get(8)&&get(12)<=20&&crc(b.subarray(0,1020))===get(1020))
  let pos=1024
  const files=Object.create(null)
  for(let i=0;i<get(12);i++){
    const a=16+48*i, raw=b.slice(a,a+36),name=dec(raw.slice(0,raw.indexOf(0)))
    const size=get(a+40)
    check(raw.includes(0)&&/^[A-Za-z0-9_-][A-Za-z0-9_.-]{0,34}$/.test(name)&&!(name in files)&&get(a+36)===pos&&size)
    const v=b.subarray(pos,pos+=size)
    check(crc(v)===get(a+44))
    files[name]=v
  }
  check(pos===b.length&&files['phrase.json']?.length<=65536,'Need an Exchange MMP1 phrase')
  const phrase=JSON.parse(dec(files['phrase.json']))
  validate(phrase)
  return {phrase,files}
}
function validate(p){
  const inRange=(x,a,b)=>Number.isInteger(x)&&x>=a&&x<=b
  check(inRange(p.steps,1,32)&&inRange(p.bpm,40,240)&&Array.isArray(p.notes)&&p.notes.length<=192)
  check(p.notes.every(n=>Array.isArray(n)&&n.length===5&&n.every((x,j)=>inRange(x,j===3?1:0,[p.steps-1,5,127,127,96][j]))))
}
function convert(p,base){
  validate(p)
  const old=parse(base),tr=model(base)==='Tracks',b=Uint8Array.from(base)
  const diff=[]
  function set(offset,value){
    if(b[offset]!==value)diff.push([offset,b[offset],value])
    b[offset]=value
  }
  set(52,p.bpm);set(tr?1636:996,p.steps-1)
  for(let i=0;i<p.steps;i++){
    const o=740+i*(tr?28:8), list=p.notes.filter(n=>n[0]===i)
    const limit=tr?6:1
    set(o+(tr?0:2),tr?(1<<Math.min(6,list.length))-1:list.length?1<<list[0][1]:0)
    list.slice(0,limit).forEach(([,tick,n,v,g],j)=>{
      const a=tr?o+4+4*j:o
      set(a,n);set(a+1,(b[a+1]&128)|g)
      if(tr)set(a+2,tick)
      set(a+3,v)
    })
  }
  const changed=parse(b)
  return {b,diff,changed,dropped:p.notes.length-changed.notes.length,prior:old.notes.length}
}
function demo(){
  return {bpm:112,steps:16,notes:[48,0,55,0,60,67,0,63,50,0,57,62,0,69,67,0].flatMap((n,i)=>n?[[i,0,n,112-i*2,4]]:[]).concat([[4,0,72,80,3]])}
}
function fixture(type){
  const t=type==='Tracks',b=new Uint8Array(t?160780:169092)
  b.set(enc(t?'USER':'RUSE'));new DataView(b.buffer).setUint32(4,b.length,true)
  b[52]=110;b.set([15,0,3,0],t?1636:996)
  return convert(demo(),b).b
}
if(typeof module!=='undefined'&&module.exports)module.exports={parse,convert,bundle,unpack,demo,model,fixture}
