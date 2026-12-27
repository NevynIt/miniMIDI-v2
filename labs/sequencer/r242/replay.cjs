const fs=require('fs'), assert=require('node:assert/strict');
const m=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/timed.wasm'))).exports;
console.log('mode,frame,status,key,value');
for(let mode=0;mode<7;mode++){
 for(let taps=0;taps<=2;taps++){
  const n=m.replay(mode,taps,0);
  assert(n>0);
  const held=new Int32Array(128);
  for(let i=0;i<n;i++){
   const row=Array.from({length:7},(_,k)=>m.field(i,k));
   const [frame,status,key,v,tempo,sync,peak]=row;
   assert(peak<=16);
   if(mode===4 && frame>20000) assert(tempo===100000 && sync===1);
   if(status!==176) {
    held[key]+=status===144?1:-1;
    assert(held[key]>=0);
   }
   if(taps===(mode===5?2:0)) console.log([mode,...row.slice(0,4)].join(','));
  }
  assert(held.every(x=>x===0));
 }
}
