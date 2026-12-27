require("./build/console.js")().then(m=>{
 for(let i=0;i<10;i++){
 const n=m._demo261(i);
 if(!n)throw Error('empty');
 for(let j=0;j<n;j++)console.log([i,...Array.from({length:9},(_,k)=>m._metric261(j,k))].join(','));
 console.log(m.UTF8ToString(m._reply261())+','+(m._hash261()>>>0));
 }
});
