const fs=require('fs'), assert=require('node:assert/strict');
const createReel=require('./build/reel.js');
const tape=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/tape.wasm'))).exports;
const samples=new Int16Array(tape.memory.buffer,tape.audio(),384000);
(async()=>{
 const r=await createReel();
 r._resetReel(1);
 assert.equal(tape.prepare(192000),0);
 const inputs=[],expected=[];
 for (const [command,gain,crc] of [[1,10000,'4c869cdf'],[1,10000,'03eae81d'],[1,10000,'066690ef'],[-1,10000,'03eae81d'],[1,5000,'3a831b74']]) {
   const row=r.UTF8ToString(r._runTurn(command,gain,0)).split(',');
   assert.equal(row.at(-1),crc);
   const get=dry=>r.HEAP16.slice(r._samples(dry)/2,r._samples(dry)/2+384000);
   const input=get(1),gold=get(0);
   if(command>0)inputs.push(Buffer.from(input.buffer));
   samples.set(input);
   assert.equal(tape.turn(command<0?4:inputs.length===1?1:3,gain,0),0);
   assert.deepEqual(samples,gold);
   samples.fill(-1111);
   assert.equal(tape.turn(0,0,0),0);
   assert.deepEqual(samples,gold);
   expected.push(Buffer.from(gold.buffer));
   console.log('PASS WASM print and no-input replay',tape.info(0),tape.info(1),crc);
 }
 r._stopReel();
 fs.writeFileSync('build/dry.raw',Buffer.concat(inputs));
 fs.writeFileSync('build/gold.raw',Buffer.concat(expected));
})().catch(err=>{console.error(err);process.exitCode=1});
