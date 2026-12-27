const fs=require('fs'), assert=require('node:assert/strict')
const x=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/action.wasm'))).exports
assert.equal(x.start(),1)
const expected=[1,1,1,2,4,1,2,0,0,1,1,0,6,1,6,1,1,2,1,5,1,8,1,1,1,1,9,1,0,0,6,1,2,0,0,6,1,2,0,1,6]
for(const line of fs.readFileSync('actions.txt','utf8').trim().split('\n')){
 const [op,v]=line.split(' ').map(Number)
 const s=x.command(op,v)
 assert.equal(s,expected.shift())
 const a=Array.from({length:15},(_,i)=>x.field(i))
 if(a[14])assert.deepEqual(a.slice(2,5),a.slice(7,10))
 console.log([op,v,s,...a].join(','))
}
assert.equal(expected.length,0)
assert.deepEqual([2,3,4].map(x.field),[5,88,1])
