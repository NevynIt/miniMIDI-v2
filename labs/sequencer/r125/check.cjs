// Independent score expectations. Compare the full sink log and every PCM byte.
const fs = require('node:fs');
const {execFileSync} = require('node:child_process');
const assert = require('node:assert/strict');
const {crc32} = require('node:zlib');
const {read, run, exportEdit} = require('./take.js');
const dir = 'build/r125/';
const table = (heading, data) => heading+'\n'+data.map(r=>r.join(',')+'\n').join('');
const file = (name,data) => {
  const path='r125/fixtures/'+name;
  if (process.argv.includes('--update')) fs.writeFileSync(path,data);
  assert.equal(fs.readFileSync(path,'utf8'),data,name);
};
const original = name => fs.readFileSync('r106/fixtures/'+name+'.csv','utf8')
  .trim().split('\n').slice(1).map(l=>l.split(',').map(Number));
const digest = pcm => crc32(pcm).toString(16).padStart(8,'0');
const eq = assert.deepEqual;
const wave = [];
async function main() {
  const engine=await require('../build/r125/answer.js')();
  function compare(name,mode,take,edit=-1,key=0,chord=0xaa) {
    const x=run(engine,mode,take,edit,key,chord);
    const input=take ? take.rows.map(r=>r.join(',')+'\n').join('') : '';
    const path=dir+name+'.pcm';
    const tools=process.argv.includes('--sanitize') ? ['run','sanitize'] : ['run'];
    for (const program of tools) {
      const text=execFileSync(dir+program,[mode,edit,key,path,chord].map(String),{input,encoding:'utf8'});
      assert.equal(text,x.text,name+' event log');
      assert.ok(fs.readFileSync(path).equals(Buffer.from(x.pcm.buffer)),name+' PCM');
    }
    let peak=0, first=-1, last=-1;
    x.pcm.forEach((v,i)=>{
      if (!v) return;
      peak=Math.max(peak,Math.abs(v));
      if (first===-1) first=i>>1;
      last=i>>1;
    });
    assert(peak>0 && peak<32767);
    wave.push([name,x.frames,x.notes.length,first,last,peak,digest(x.pcm)]);
    return x;
  }
  const control=compare('control',0), held=compare('hesitation',1);
  const live=compare('chord',2), empty=compare('unpatched',3);
  const pair=held.take, answer=live.take;
  const keys=compare('played',4,pair), grid=compare('grid',5,pair);
  const saved=compare('answer',6,answer), edit=compare('edit',6,answer,1,82);
  const both=compare('trade',7,pair);
  const changed=exportEdit(answer,edit);
  const loaded=compare('reload',6,JSON.parse(JSON.stringify(changed)));
  eq(loaded.notes,edit.notes);
  assert(Buffer.from(loaded.pcm.buffer).equals(Buffer.from(edit.pcm.buffer)));
  eq(read(control.text,'G'),original('score').map(([f,i,origin,session,...g])=>[f,...g]));
  eq(control.notes,original('deliveries').map(([f,i,...n])=>[f,...n]));
  assert.equal(digest(control.pcm),'8be76c78');
  for (const s of [control,held,live,empty,both]) eq(read(s.text,'C'),original('clip'));
  // Only the F attack moved. The existing note-off stays at 36,048.
  const delay=events=>events.map(([f,...rest])=>[f===30048?32448:f,...rest]);
  eq(read(held.text,'G'),delay(read(control.text,'G')));
  eq(held.notes,delay(control.notes));
  eq(empty.notes,held.notes);
  assert(Buffer.from(empty.pcm.buffer).equals(Buffer.from(held.pcm.buffer)));
  assert.equal(empty.take.rows.length,0);
  eq(read(empty.text,'P'),[[18,24,0,54,0]]);
  eq(read(held.text,'P'),[[18,24,0,54,42]]);
  eq(read(live.text,'P'),[[42,24,8,54,8]]);
  const kept=(x,ports)=>x.notes.filter(n=>ports.includes(n[2])).map(([f,t,s,...bytes],i)=>
    [i+1,f,f*120,[14,6,20].indexOf(s),...bytes]);
  eq(pair.rows,kept(held,[14,6]));
  eq(answer.rows,kept(live,[20]));
  const solo=(set,shift=0)=>set.map(([,f,t,src,...bytes])=>[f-shift,2,6,...bytes]);
  eq(keys.notes,solo(pair.rows.slice(0,8)));
  eq(grid.notes,solo(pair.rows.slice(8,16),192000));
  assert.equal(keys.notes[2][0]-grid.notes[2][0],2448);
  assert.equal(keys.notes[3][0]-keys.notes[2][0],3600);
  assert.equal(grid.notes[3][0]-grid.notes[2][0],4980);
  // No monitor route can double these attacks, including the first downbeat.
  for (const s of [keys, grid, saved, edit, loaded]) {
    eq(read(s.text,'T'),[[0,0,0,0,0,0,4,0]]);
    assert.equal(s.notes.length,8);
  }
  const b=read(both.text,'B');
  eq(b.map(([id,f,tr,...bytes])=>[f,tr,tr+12,...bytes]),
     both.notes.filter(([f,t])=>f>=384000&&f<576000&&t!==3));
  eq(b.map(([id,f])=>[id,f]),[
    [9,384000],[10,388980],[1,408048],[11,414000],[2,414048],[12,418980],[3,440448],[4,444048],
    [5,480048],[6,486048],[13,504000],[14,508980],[7,522048],[8,528048],[15,546000],[16,550980]]);
  eq(both.notes.filter(n=>n[0]>=576000),held.notes.filter(n=>n[0]>=576000));
  assert.equal(both.take.rows.length,0);
  const queries=read(live.text,'Q');
  eq(queries,[[240000,287952,288000,0,0,60,64,67,71],[336000,348048,384000,1,0,62,65,69,72],
              [624000,624048,672000,2,4,67,70,74,77]]);
  eq(read(live.text,'D'),[[288000,0,0,1],[384000,4,1,1],[672000,0,1,2]]);
  eq(read(live.text,'T')[0].slice(0,6),[0,3,1,2,4,4]);
  for (const [q,,,,, ...chord] of queries) {
    for (const f of [q-12000,q+12000])
      eq(live.notes.filter(n=>n[0]===f && n[2]===14).map(n=>n.slice(3)),
         chord.map((k,i)=>f<q?[146,k,88+4*i]:[130,k,0]));
  }
  const targets=[[390000,74,95],[420000,84,70],[438000,81,95],[468000,74,70]];
  eq(live.notes.filter(n=>n[2]===20),
     targets.flatMap(([f,k,v])=>[[f,5,20,144,k,v],[f+12000,5,20,128,k,0]]));
  eq(saved.notes,solo(answer.rows,384000));
  eq(edit.notes,saved.notes.map(n=>n.map((v,i)=>i===4&&v===84?82:v)));
  assert.equal(answer.rows[2][5],84);
  // Exactly one edit, both members of the pair, with the original capture untouched.
  eq(changed.rows,answer.rows.map(r=>r.map((v,i)=>i===5&&v===84?82:v)));
  const diff=(a,b)=>a.pcm.findIndex((v,i)=>v!==b.pcm[i])>>1;
  assert.equal(diff(control,held),30050);
  const firstPitchChange=diff(saved,edit);
  assert.equal(firstPitchChange,36002);
  assert.equal(diff(both,held),384000);
  // Bad time, duplicate ID, missing release, wrong source or note, bad pitch.
  for (const damage of [r=>r[0][2]++,r=>r[1][0]=1,r=>r.pop(),r=>r[0][3]=0,r=>r[1][5]++,
                        r=>r[0][5]=128,r=>r[0][1]+=2**32]) {
    const copy=structuredClone(answer);
    damage(copy.rows);
    assert.throws(()=>run(engine,6,copy));
  }
  assert.throws(()=>run(engine,6,answer,4,77));
  eq(run(engine,6,answer).notes,saved.notes);
  // Same renderer, different held chord. The answer follows the current keys.
  const major=compare('major',2,null,-1,0,0x15);
  eq(read(major.text,'Q')[1],[336000,348048,384000,1,0,60,64,67,0]);
  eq(major.take.rows.filter(r=>r[4]===144).map(r=>r[5]),[72,79,76,72]);
  for (const mask of [0,0xff,256]) assert.throws(()=>run(engine,2,null,-1,0,mask));
  eq(run(engine,2).take.rows,answer.rows);
  if (process.argv.includes('--chords')) {
    let count=0;
    for (let mask=1; mask<256; ++mask) {
      if (fs.existsSync('/tmp/minimidi-watch-20261219/STOP')) throw Error('STOP');
      const keys=[60,62,64,65,67,69,71,72].filter((k,i)=>mask&(1<<i));
      if (keys.length>4) continue;
      const take=run(engine,2,null,-1,0,mask).take;
      const pitches=take.rows.filter(e=>e[4]===144).map(e=>e[5]);
      eq(pitches,[keys[0],keys.at(-1),keys[keys.length>>1],keys[0]].map(k=>k+12));
      eq(run(engine,6,take).notes,solo(take.rows,384000));
      ++count;
    }
    assert.equal(count,162);
    console.log('All 162 held chords returned and replayed through WASM');
  }
  // Machine-readable handoff. Frame zero names the first Play throughout.
  for (const [name,data] of Object.entries({'played-grid':pair,'delta':answer,'delta-edit':changed}))
    file(name+'.json', JSON.stringify(data)+'\n');
  const old=read(control.text,'G');
  file('hesitation.csv',table('frame,original_frame,sequence,cable,status,data1,data2',
    read(held.text,'G').map(([at,...bytes],i)=>[at,old[i][0],i,...bytes])));
  file('trade.csv',table('row,frame,track,status,key,velocity',b));
  const score=read(live.text,'G').map(([f,c,s,a,b])=>[f,'gesture',c,s,a,b]);
  for (const [ask,returned,boundary,outcome,,...chord] of queries) {
    const result=['late','accepted','bad-crc'][outcome];
    score.push([ask,'ask',...chord],[returned,result,boundary,'','','']);
  }
  for (const [f,t,s,status,key,velocity] of live.notes.filter(n=>n[2]===20))
    score.push([f,'delta',s,status,key,velocity]);
  file('chord.csv',table('frame,action,a,b,c,d',score.sort((a,b)=>a[0]-b[0])));
  file('renders.csv',table('pass,frames,events,first,last,peak,stereo_crc32',wave));
  console.log(wave.map(row=>row.join(' ')).join('\n'));
  console.log('Native/WASM matched. One edited pitch first changes PCM at frame',firstPitchChange);
}
main().catch(e=>{ console.error(e); process.exitCode=1; });
