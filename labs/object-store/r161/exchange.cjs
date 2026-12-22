const fs=require('node:fs');
const run=require('./exchange.js');
(async()=>{
 const m=await run();
 const project=fs.readFileSync('Relay.mmp');
 if(project.length>1048576)throw Error('host staging limit');
 m.HEAPU8.set(project,m._start());
 const size=m._edit(project.length);
 if(!size||size>1048576)throw Error('export failed');
 fs.writeFileSync('Return.mmp',m.HEAPU8.slice(m._result(),m._result()+size),{flag:'wx'});
})().catch(err=>{console.error(err);process.exitCode=1;});
