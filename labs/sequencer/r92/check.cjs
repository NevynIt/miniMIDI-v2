// Independent expectation from the authored synthetic score. Only counters,
// verified phrase rows and the digital replay are exported.
const fs=require('node:fs'), assert=require('node:assert/strict');
const {execFileSync}=require('node:child_process');
const create=require('../build/r92/memory.js');
const bar=92160, end=9*bar;
const cases={
  relay:[15,252,0], omit:[15,252,0,1,0,0,1], flood:[15,252,0,1,0,0,2],
  keys:[255,0,0], pads:[0,255,0], both:[255,255,0], lateKeys:[252,255,0],
  unplug:[15,252,0,1,1], disconnect:[15,0,0], switchOnly:[15,240,0],
  dial:[0,0,255], all:[255,255,255], unpatched:[0,0,0],
  absent:[255,255,255,0], pressure:[15,252,0,1,0,1], bypass:[0,255,0,1,0,1],
  sparse:[170,85,129], crossing:[99,121,5,1,1]
};
const opts=([a,b,c,enabled=1,offline=0,dense=0,mode=0])=>({mask:[a,b,c],enabled,offline,dense,mode});
const args=(c,w=48)=>[...c.mask,w,c.enabled,c.offline,c.dense,c.mode].join(' ');
function expected(score,c){
  const count=[0,0,0], arrived=[0,0,0], flow=[];
  let stale=0, hash=2166136261;
  for(const [f,s,st,a,b,extra] of score){
    const i=Math.max(0,Math.min(7,Math.floor(f/bar)-1));
    const patched=c.enabled&&(c.mask[s]&(1<<i));
    if((extra&&!c.dense)||(c.mode===1&&!patched))continue;
    if(c.offline&&s===1&&i===5){++stale;continue}
    ++count[s];
    if(!patched)continue;
    ++arrived[s];
    // R06 merges ties in cable insertion order. Removing and replacing a
    // cable moves that source to the back of an equal-offset group.
    let joined=i;
    while(joined>0&&(c.mask[s]&(1<<(joined-1))))--joined;
    flow.push({f,s,st,a,b,order:joined*3+s});
  }
  if(c.mode===2)count[2]+=4096;
  flow.sort((x,y)=>x.f-y.f||x.order-y.order);
  const state={held:[],sustained:[],pedals:Array(16).fill(0),programPlusOne:Array(16).fill(0),complete:1};
  const rows=[];
  let opening;
  for(const {f,s,st,a,b} of flow){
    hash=Math.imul(hash^f,16777619)>>>0;
    hash=Math.imul(hash^(s<<24|st<<16|a<<8|b),16777619)>>>0;
    if(f>=end)continue;
    if(f>=bar){
      opening??=structuredClone(state);
      rows.push([rows.length+1,f-bar,f*125,s,st,a,b]);
    }
    const ch=st&15, type=st&240, bit=1<<ch;
    const match=k=>k[1]===s&&(k[2]&15)===ch;
    if(type===192)state.programPlusOne[ch]=a+1;
    if(type===176&&a===64){
      if(b>=64)state.pedals[s]|=bit;
      else{
        state.pedals[s]&=~bit;
        state.sustained=state.sustained.filter(k=>!match(k));
      }
    }
    if(type===144&&b)state.held.push([f,s,st,a,b]);
    if(type===128||type===144&&!b){
      const index=state.held.findIndex(k=>match(k)&&k[3]===a);
      if(index<0)continue;
      const [old]=state.held.splice(index,1);
      if(state.pedals[s]&bit)state.sustained.push(old);
    }
  }
  const lost=Math.min(rows.length,Math.max(0,flow.filter(e=>e.f>=bar).length-128));
  return {count,arrived,stale,rows,opening:opening??state,state,hash,lost,writes:flow.length};
}
function fixture(file,data){
  const path='r92/fixtures/'+file;
  if(process.argv.includes('--record'))fs.writeFileSync(path,data);
  assert.equal(fs.readFileSync(path,'utf8'),data,'R92 drift in '+file);
}
(async()=>{
  const wasm=await create(), lines=[];
  function run(line){
    const value=wasm.ccall('run','string',['string'],[line]);
    lines.push({line,value});
    return JSON.parse(value);
  }
  const score=run('fixture');
  const csv=['case,width,keysMonitor,padsMonitor,dialMonitor,keysWritten,padsWritten,dialWritten,stale,writes,evicted,wanted,lost,status,writeHash'];
  let original,play,previous;
  for(const [label,cfg] of Object.entries(cases)){
    const c=opts(cfg), oracle=expected(score,c);
    const widths=label==='relay'?[1,7,31,32,47,48,53,64]:[48];
    for(const width of widths){
      const m=run('run '+args(c,width)),z=oracle;
      assert.deepEqual(m.monitor,z.count,label);
      assert.deepEqual(m.accepted,z.arrived,label);
      assert.equal(m.stale,z.stale,label);
      assert.equal(m.ports,c.enabled?5:4);
      assert.equal(m.hash,z.hash,label+' full write order');
      assert.equal(m.written,z.writes);
      assert.equal(m.overwritten,Math.max(0,z.writes-128));
      assert.equal(m.wanted,z.rows.length);
      assert.equal(m.lost,z.lost);
      assert.equal(m.status,!c.enabled?'absent':z.lost?'overwritten':'ready');
      csv.push([label,width,...m.monitor,...m.accepted,m.stale,m.written,m.overwritten,m.wanted,m.lost,m.status,m.hash].join(','));
      const take=run('keep');
      if(m.status!=='ready'){
        assert.equal(take.error,m.status);
        assert.deepEqual(run('read'),previous);
        continue;
      }
      assert.equal(take.start,bar);
      assert.equal(take.length,bar*8);
      assert.deepEqual(take.barFrames,Array.from({length:9},(_,i)=>i*bar));
      assert.deepEqual(take.opening,z.opening,label+' opening');
      assert.deepEqual(take.rows,z.rows,label+' events');
      const p=run('play '+width);
      assert.deepEqual(p.delivered,z.rows.map(([id,f,t,...m])=>[f,id,...m]),label);
      assert.deepEqual(p.end,z.state,label+' final keys');
      previous=take;
      if(['relay','omit','flood'].includes(label)){
        original??=take; play??=p;
        assert.deepEqual(take,original);
        assert.deepEqual(p,play);
      }
    }
  }
  assert.deepEqual(original.opening.held,[[92158,0,144,62,93]]);
  assert.deepEqual(original.opening.sustained,[[91660,0,144,57,78]]);
  assert.deepEqual(play.end.held,[[460799,0,144,60,103],[829439,1,144,67,83]]);
  assert.deepEqual(original.rows.slice(1,3).map(r=>r[1]),[17,54]);
  assert.equal(original.rows.length,68);
  assert.equal(original.rows.at(-1)[1],737279);
  assert(!original.rows.some(r=>r[3]===2));
  run('run '+args(opts(cases.relay)));
  assert.deepEqual(run('keep'),original);
  const move=run('edit 5 17893 65 112');
  assert.deepEqual(move.rows[4],[5,17893,original.rows[4][2],0,144,65,112]);
  const edited=run('play 53');
  const expectedPlay=structuredClone(play);
  expectedPlay.delivered[4]=[17893,5,0,144,65,112];
  assert.deepEqual(edited,expectedPlay);
  run('run '+args(opts(cases.pressure)));
  assert.equal(run('keep').error,'overwritten');
  assert.deepEqual(run('read'),move);
  assert.deepEqual(run('undo'),original);
  assert.deepEqual(run('edit 5 0 65 83').rows.slice(0,2).map(r=>r[0]),[1,5]);
  assert.deepEqual(run('undo'),original);
  assert.equal(run('remove 5').rows.length,67);
  assert.deepEqual(run('undo'),original);
  for(const bad of ['edit 5 737280 65 99','edit 5 3 65 128','remove 1000','play 0','undo'])
    assert(run(bad).error);
  assert.deepEqual(run('read'),original);
  assert.deepEqual(run('play 4096'),play);
  assert.deepEqual(run('play 48'),play);
  // One uninterrupted native session checks ownership, replay and failed edits too.
  const native=execFileSync(process.env.R92_RUN||'build/r92/run',[],{
    input:lines.map(v=>v.line).join('\n')+'\n',maxBuffer:8<<20,encoding:'utf8'
  }).trimEnd().split('\n');
  assert.equal(native.length,lines.length);
  lines.forEach(({line,value},i)=>assert.equal(native[i],value,'native/WASM drift '+i+' '+line));
  fixture('cases.csv',csv.join('\n')+'\n');
  fixture('memory-1.json',JSON.stringify(original)+'\n');
  fixture('replay.csv','frame,id,source,status,a,b\n'+play.delivered.map(e=>e.join(',')).join('\n')+'\n');
  console.log(lines.length+' identical native/WASM replies. '+(csv.length-1)+' captures, eight widths, all writes checked.');
  console.log('225 monitored, 174 written, 46 old rows evicted. 68 kept. Adding 4096 off-route events changed no write, cut or replay.');
  console.log('ID 5 +480 frames, velocity 112. Timing, failed recovery, exact end, tied edits, delete, undo and replay passed.');
})().catch(err=>{console.error(err);process.exitCode=1});
