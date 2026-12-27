const {replay,field}=new WebAssembly.Instance(new WebAssembly.Module(require('fs').readFileSync('build/history.wasm'))).exports
for(let m=0;m<5;m++){
 const n=replay(m)
 if(n!==[68,68,-2,-1,-3][m]||field(0,6)!==2||field(0,7)!==1||field(0,8)!==12)throw Error(m)
 if(m>1)continue
 console.log('frame,id,source,status,a,b')
 for(let i=0;i<n;i++)console.log([field(i,0),i+1,...[1,2,3,4].map(c=>field(i,c))].join(','))
}
