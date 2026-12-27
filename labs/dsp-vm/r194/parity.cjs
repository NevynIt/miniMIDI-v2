const fs=require('fs'), assert=require('assert'), crypto=require('crypto')
const a=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('synth.wasm'))).exports
a._initialize()
const raw=new Uint8Array(a.memory.buffer,a.input(),340)
raw.set(fs.readFileSync('example.cpb'))
const hash=()=>crypto.createHash('sha256').update(new Uint8Array(a.memory.buffer,a.play(4,0,0),192000)).digest('hex')
assert.equal(hash(),'9be76f37500932358c812b88a5dfb4dd5c807c900ccf79bdb3676d110825389e')
raw[124]=13;assert.equal(a.play(4,0,0),0)
let exact=0,total=0
for(let line of fs.readFileSync('renders.csv','utf8').trim().split('\n').slice(1)){
 let [path,j,,,,,,expected]=line.split(',')
 let b=require('child_process').execFileSync('unzip',['-p','/tmp/minimidi-circuit/Tracks.zip',path])
 raw.set(b.subarray(+j,+j+340))
 total++;if(hash()===expected)exact++;else console.log(path,j)
}
console.log(exact,total)
assert.equal(exact,245)
