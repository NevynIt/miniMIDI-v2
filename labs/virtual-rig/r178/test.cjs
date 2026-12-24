const assert=require('node:assert/strict')
const fs=require('node:fs')
const read=fs.readFileSync
async function test(){
 const x=await require('./player.js')()
 const push=data=>{const ptr=x._buffer(data.length);x.HEAPU8.set(data,ptr)}
 const open=data=>{push(data);assert(x._loadProject())}
 const cmd=(...args)=>assert(x._cmd(...args),args.join(' '))
 const bytes=(p,n)=>Buffer.from(x.HEAPU8.slice(p,p+n))
 const save=()=>{const n=x._storeProject();assert(n);return bytes(x._projectData(),n)}
 const state=()=>{let p=x._buffer(2048);x._view(p,p+1500,0);return x.HEAP32.slice(p/4,p/4+352)}
 function peak(n){
   let max=0
   while(n--){const i=x._render()/2;for(let s of x.HEAP16.subarray(i,i+960))max=Math.max(max,Math.abs(s))}
   return max
 }
 const first=read('pack/Crossing.mmp')
 x.HEAPU8.set(first,x._input())
 assert.equal(x._start(first.length,127),0)
 for(const [name,ptr,size] of [['events.bin',x._trace(),x._rows()*12],['take.pcm',x._audio(),1600000],['After.mmp',x._output(),x._sizeOut()]]){
   const b=bytes(ptr,size)
   assert(b.equals(read('gold/'+name)),name)
   console.log('WASM / Android exact',name,size)
 }
 for(let i=0;i<2;i++){push(read(i?'pack/GM/TimGM6mb.sf2':'pack/Pocket.pcm'));assert(x._install(i))}
 open(read('gold/After.mmp'));cmd(10,1,6,0)
 fs.writeFileSync('Return.mmp',save())
 for(let i=0;i<136;i++){
   if(!i){open(first);cmd(0,1)}
   cmd(10,1,16+i);cmd(12,1,i<128?60:36,110);assert(peak(45),String(i))
   cmd(1);cmd(2)
 }
 console.log('136 GM programs and kits sounded')
 for(const name of ['Drum-Room','Glass-Harbour','Moon-Kite','Red-Line']){
   open(read('pack/'+name+'.mmp'));cmd(0,1);cmd(31);cmd(3,1);assert(peak(150));cmd(3,0)
 }
 for(let scene=0;scene<5;scene++){
   for(let n=1;n<=32;n++){cmd(35,scene,n);assert.equal(state()[346+scene],n)}
 }
 assert(!x._cmd(35,0,33,0)&&!x._cmd(34,0,9,0))
 const chain=[0,1,2,3,4,0,2,3].reduce((v,n,i)=>v|(n<<(3*i)),0)
 cmd(34,chain,8);open(save());assert.equal(state()[345],chain);cmd(0,1)
 console.log('A–E lengths 1–32, 8-entry chain persisted, 33 and 9 refused')
 cmd(35,0,8);cmd(35,4,16);cmd(34,32,3)
 open(save());cmd(0,1);cmd(3,1);x._mute(1);cmd(101,144,61,97);cmd(28,2,85,0);assert.equal(peak(145),0);cmd(101,128,61,0);assert.equal(state()[351],4)
 x._mute(0);cmd(12,1,60,101);assert(peak(20));cmd(12,1,60,0);cmd(3,0)
 cmd(34,2304,5);cmd(10,1,56);const aa=save();open(aa)
 const v=state();assert(v[344]===5&&v[345]===2304&&v[256]===56&&!v[1])
 fs.writeFileSync('AAEEA.mmp',aa)
 console.log('Four songs, mixed kit, mute through AEA, AAEEA with Violin reopened stopped')
}
test().catch(e=>{console.error(e);process.exitCode=1})
