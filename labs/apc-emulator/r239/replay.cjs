const fs=require('fs'),w=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/mapper.wasm'))).exports
if(!w.start(0))throw Error('start')
for(const line of fs.readFileSync('reports.csv','utf8').trim().split('\n')){
 if(!w.send(...line.split(',').map(Number)))throw Error(line)
 console.log(Array.from({length:9},(_,i)=>i<6?w.readout(i):w.readout(i).toString(16).padStart(6,'0')).join(','))
}
