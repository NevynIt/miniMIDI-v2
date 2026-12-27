const fs=require('fs');
const m=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/player.wasm'))).exports;
console.log('case,frame,tick,kind,target,value');
for(let mode=0;mode<4;mode++){
 const n=m.replay(mode);
 if(n<=0)throw Error(n);
 for(let i=0;i<n;i++) console.log([mode,...Array.from({length:5},(_,k)=>m.field(i,k))].join(','));
}
