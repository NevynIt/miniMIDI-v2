const fs=require('fs'),assert=require('node:assert/strict')
function load(name){
 const mod=new WebAssembly.Module(fs.readFileSync('build/'+name+'.wasm'))
 assert.deepEqual(WebAssembly.Module.imports(mod),[])
 return new WebAssembly.Instance(mod).exports
}
const player=load('slice')
function render(){
 assert.equal(player.replay(32,96),0)
 return new Int16Array(player.memory.buffer,+player.pcm,6144).slice()
}
const alone=render()
assert(alone.some(Boolean))
const room=load('action')
assert.equal(room.start(),1)
const ticks=[[1,2,0,2,77],[0,0,0,0,77],[5,1,0,0,77],[0,3,1,0,77],[1,4,0,2,88],[5,4,0,0,88],[0,0,0,2,42],[0,0,0,0,42],[6,5,0,0,42],[1,1,0,2,100],[1,2,0,2,21],[1,3,0,4,21],[1,4,0,4,21],[1,5,0,4,21],[1,6,0,2,52],[0,0,0,6,52]]
let passes=0
for(const line of fs.readFileSync('actions.txt','utf8').trim().split('\n')){
 const [op,v]=line.split(' ').map(Number)
 const s=room.command(op,v)
 const a=Array.from({length:13},(_,i)=>room.field(i))
 if(!op)assert.deepEqual([s,a[3],a[4],a[5],a[9]],ticks.shift())
 if(a[1])assert.deepEqual(a.slice(8,10),a.slice(10,12))
 assert(a[0]<=4)
 if(v===25)assert.equal(s,9)
 if(op===8)assert.equal(s,8)
 if(v===27)assert.equal(s,6)
 assert.deepEqual(render(),alone)
 passes++
 console.log([op,v,s,...a].join(','))
}
assert(!ticks.length)
console.error('PASS standalone PCM vs',passes,'interleaved renders of 3072 stereo frames each',require('crypto').createHash('sha256').update(alone).digest('hex'))
