const fs=require('fs'), assert=require('assert/strict'),{read,example,schedule}=require('./profile');
const c=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('clock.wasm'))).exports;c._initialize();
console.log('bytes',c.bytes());
assert.throws(()=>read(new Uint8Array(12)));
for(const r of [false,true]){
 let s=example(r),a=s.tracks[0].patterns[0];
 const go=(chain=[0],seed=1,w=32)=>schedule(c,s,0,chain,seed,w);
 const notes=q=>q.events.filter(x=>x[1]===144);
 assert.deepEqual(go([0,1]),go([0,1],1,257));
 assert.equal(notes(go([0,1]))[5][0],96000);
 assert.equal(go().events.find(e=>e[1]===128)[0],9000);
 assert.equal(go().events.find(e=>e[2]===74&&e[3]===24)[0],18000);
 console.log("Note-on frames at 120 BPM",notes(go([0,1])).map(n=>n[0]).join(","));
 s.swing=60;assert.equal(notes(go())[1][0],19200);s.swing=50;
 a.rate=5;assert.equal(go().frames,192000);a.rate=3;
 a.steps[0].notes[0].delay=2;
 assert.deepEqual(notes(go())[0].slice(0,4),[2000,144,50,96]);
 a.steps[0].prob=0;
 assert.equal(notes(go())[0][0],18000);
 a.dir=1;assert.equal(notes(go())[0][0],18000);
 a.dir=2;assert.equal(go().frames,180000);
 a.dir=3;assert.deepEqual(go(),go());
 assert.throws(()=>go([9]));
 console.log(r?'Rhythm':'Tracks','chain, window, gate, CC, micro, probability, direction OK');
}
if(process.argv[2]){
 const d=process.argv[2];let total=0,hits=0,chains=0,rejected={};
 for(const f of fs.readdirSync(d)){
 let s=read(fs.readFileSync(d+'/'+f));
 for(const group of [s.tracks.map(l=>l.chain),...s.scenes.filter(Boolean)])for(let t=0;t<8;t++){
 try{schedule(c,s,t,group[t]);chains++}catch(e){rejected[e.message]=(rejected[e.message]||0)+1}
 }
 for(let t=0;t<8;t++)for(let p=0;p<8;p++){
 try{const x=schedule(c,s,t,[p]);total++;hits+=x.events.filter(e=>e[1]===144).length}
 catch(e){throw Error(f+' '+t+' '+p+' '+e)}
 }
 }
 console.log(total,'patterns',hits,'attacks');
 console.log(chains,'saved lane chains including scene assignments',rejected);
}
const bytes=Buffer.alloc(160780);
bytes.write('USER');bytes.writeUInt32LE(bytes.length,4);bytes[52]=120;bytes[53]=50;
bytes[56]=1;bytes[72]=bytes[73]=5;bytes[80]=bytes[81]=2;
bytes[52724-32]=33;bytes[52724-128]=90;bytes[52724-96]=7;bytes[52726]=3;
const imported=read(bytes);
assert.deepEqual(imported.scenes[0][6],[5]);
assert.deepEqual(imported.scenes[0][2],[2]);
assert.deepEqual(schedule(c,imported,2,[0]).events.filter(e=>e[1]===144).map(e=>e[0]),[0,5000]);
console.log('Tracks distinct MIDI/drum scene, mask 33 at frames 0 and 5000 OK');
