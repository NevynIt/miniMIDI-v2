import {phrase} from './session.mjs';
import {execFileSync} from 'node:child_process';
import assert from 'node:assert/strict';
const py=`import sys,zipfile
z=zipfile.ZipFile('/tmp/minimidi-circuit/'+sys.argv[1]+'.zip')
for n in z.namelist():
 if n.endswith('.ncs') and not n.startswith('__MACOSX/'): sys.stdout.buffer.write(z.read(n))`;
for(const model of ['Tracks','Rhythm']){
 const sessions=execFileSync('python3',['-c',py,model],{maxBuffer:8000000});
 const length=model==='Tracks'?160780:169092;
 assert.equal(sessions.length,length*(model==='Tracks'?31:16));
 let count=0,hits=0;
 for(let i=0;i<sessions.length;i+=length){
  const bytes=sessions.subarray(i,i+length),copy=Buffer.from(bytes);
  for(let block=0;block<64;block++){
   if(model==='Tracks'&&block>=16&&block<48)continue;
   const p=phrase(bytes,block);
   assert.equal(p.model,model);count++;hits+=p.notes.filter(x=>x!==null).length;
  }
  assert.deepEqual(bytes,copy);
  assert.throws(()=>phrase(bytes.slice(1)));
  assert.throws(()=>phrase(bytes,64));
  copy[9]=200;assert.throws(()=>phrase(copy));
 }
 console.log(model,count,'first halves,',hits,'projected hits, unchanged bytes');
}
