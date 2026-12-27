const w=new WebAssembly.Instance(new WebAssembly.Module(require('fs').readFileSync('build/lights.wasm'))).exports
w.start()
for(let i=0;i<5;i++){
 if(!w.show(i===4?2:+!!i,60,+(i>=2),+(i===3)))throw Error('view')
 let total=0,hit=0
 for(let n;n=w.refresh();){
  if(n>8||(total+=n)>55)throw Error('feedback')
  for(let j=0;j<n;j++)if(((w.lamp(j)>>8)&255)===8)hit=w.lamp(j)
 }
 const colors=[12,i<2?51:36,36].map((x,k)=>w.color(k,x).toString(16).padStart(6,'0'))
 console.log([i,...colors,total,hit.toString(16).padStart(8,'0')].join(','))
}
