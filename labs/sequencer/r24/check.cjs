// Compare complete native/WASM traces, then start a separate player from the files.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const {spawnSync}=require('node:child_process');
const f=require('./files.js');
const {actions,call:scoreCall}=require('../r04/fixture.js');
const run=process.env.R24_RUN||'build/r24/run';
const read=file=>fs.readFileSync('r24/fixtures/'+file,'utf8');
function output(file,data) {
  const name='r24/fixtures/'+file;
  if (process.argv.includes('--update')) fs.writeFileSync(name,data);
  assert.ok(fs.readFileSync(name).equals(Buffer.from(data)),name+' differs');
}
function native(path,cmds) {
  const p=spawnSync(path,[],{input:cmds.join('\n')+'\n',encoding:'utf8',maxBuffer:16<<20});
  assert.equal(p.status,0,p.stderr.slice(0,600));
  return p.stdout.trim().split('\n').map(l=>JSON.parse(l));
}
const state = s => [s.start,s.tick,s.length,s.offsets,s.project,s.rows,s.states];
const key = k=>[k[2],k[4]];
const signal = r => r[4]===-1?[r[1],r[7],...r.slice(9)]:[r[1],...r.slice(4,7)];
async function verify() {
  const eng=await require('../build/r24/player.js')();
  function both(cmds) {
    const results=native(run,cmds);
    for(const [i,cmd] of cmds.entries())
      assert.deepEqual(f.call(eng,cmd),results[i],cmd.slice(0,30));
    return results;
  }
  const commands=[1,17,47,48,64,127,1024,1008000].map(n=>'capture normal '+n);
  const [s,...other]=both(commands);
  for (const result of other) assert.deepEqual(result,s);
  assert.equal(s.status,'ready');
  assert.deepEqual([s.start,s.tick,s.length,s.bars,s.total,s.evicted,s.lost],[96000,11520000,883200,8,60,8,0]);
  assert.deepEqual(s.offsets,[0,96000,192000,307200,422400,537600,652800,768000,883200]);
  const subset = rows=>rows.filter(r=>r[1]>=s.start && r[1]<s.start+s.length)
    .map((r,i)=>[i+1,r[1]-s.start,...r.slice(2)]);
  assert.deepEqual(s.rows,subset(s.reference));
  assert.deepEqual(s.project.held.map(key),[[50,0],[76,0],[50,1]]);
  assert.deepEqual(s.states[4].held.map(key),[[50,1]]);
  assert.deepEqual(s.states[5].held,[]);
  assert.deepEqual(s.states.at(-1).held.map(key),[[60,1]]);
  assert.deepEqual(s.states.at(-1).guestA.map(key),[[57,0],[60,0],[64,0]]);
  assert.deepEqual(s.states.at(-1),s.atEnd);
  assert.deepEqual(s.live.held,[]);
  const at=t=>s.states[s.rows.findIndex(r=>r[1]+s.start===t)];
  assert.deepEqual(at(451117).held.map(key),[[67,1]]);
  assert.deepEqual(at(462501).held,[]);
  assert.equal(s.rows[0][1],0);
  assert.equal(s.states[0].controls[12],127);
  assert.equal(s.states.at(-1).controls[11],112);
  assert.equal(s.live.controls[11],5);
  assert.equal(s.rows.filter(r=>r[8]===2).length,2);
  assert.deepEqual(s.rows.filter(r=>r[1]===192000).map(r=>r[4]),[0,1,2,3,4,-1,-1,-1]);

  // Check all of the original Glasshouse callbacks before inspecting added live moves.
  const baseline=fs.readFileSync('r04/fixtures/trace.csv','utf8').trim().split('\n').slice(1)
    .map(l=>l.split(',')).filter(r=>r[0]==='straight');
  const score=s.reference.filter(r=>r[12]===0);
  assert.equal(score.length,49);
  for (const [i,r] of score.entries()) {
    const b=baseline[i];
    assert.deepEqual([r[1],r[2],r[3]],[+b[2],+b[4],+b[6]]);
    if(r[4]===-1) assert.deepEqual(r.slice(7),b.slice(9,15).map(Number));
    else assert.deepEqual([f.kinds[r[4]],r[5],r[6]],[b[5],+b[7],+b[8]]);
  }
  const sweep=read('sweep.csv').trim().split('\n').slice(1).map(l=>l.split(','));
  assert.deepEqual([s.project.controls[9],s.project.controls[10],s.project.controls[8]],sweep[1].slice(10).map(Number));
  for (const [i,entry] of sweep.slice(0,2).entries()) {
    const orig=score[+entry[5]];
    assert.equal(i?orig[11]:orig[6],+entry[9]);
  }
  for(const entry of sweep.slice(2)) {
    const i=s.rows.findIndex(r=>r[1]+s.start===+entry[4] &&
      (r[4]===4 ? (r[5]===1?'Sweep':'Colour') : r[9]===176 ? (r[10]===1?'Knob':'CC74') : '')===entry[8]);
    assert.ok(i>=0);
    const v=s.states[i].controls;
    assert.deepEqual([v[9],v[10],v[8]],entry.slice(10).map(Number));
  }
  const knob=s.rows.find(r=>r[1]===212417);
  assert.deepEqual(knob.slice(9),[176,1,112,2]);
  assert.equal(at(316800).controls[8],-4000);
  const [good,short,missing,overflow,kept,jump]=both(['capture normal 64','capture short 64',
     'capture missing 64','capture overflow 64','view','capture jump 64']);
  for (const [test,status] of [[short,'short'],[missing,'missing'],[overflow,'overwritten']]) {
    assert.equal(test.status,status);
    assert.ok(!test.rows && !test.project);
  }
  assert.equal(overflow.lost,14);
  assert.deepEqual(state(kept),state(good));
  const suffix=subset(jump.reference);
  assert.deepEqual(jump.reference.filter(r=>r[1]<s.start),s.reference.filter(r=>r[1]<s.start));
  assert.deepEqual(suffix.map(r=>[r[1],r[9],r[10]]),
    [[0,144,69],[6000,133,76],[6000,149,76],[12000,128,69],[24000,133,76]]);
  assert.deepEqual(jump.live.held.map(key),[[50,0],[50,1]]);
  assert.deepEqual(jump.live.controls,s.project.controls);
  assert.deepEqual(at(864000).controls.slice(0,4),[100000,11,21,1]);
  assert.deepEqual(at(864000).controls.slice(8,9),[8000]);

  const restore=f.restore(f.project(s),f.csv(s.rows));
  const [reset,changed,deleted,added,bad,unchanged] = both([
    restore, 'edit '+knob.map((v,i)=>i===11?0:v).join(' '),'erase '+knob[0],
    'add '+knob.join(' '),restore+' 0','view']);
  assert.deepEqual(state(reset),state(s));
  assert.equal(changed.states[knob[0]-1].controls[8],-10000);
  assert.equal(changed.states[knob[0]].controls[8],-4000);
  assert.equal(deleted.rows.length,59);
  assert.equal(added.rows.length,60);
  assert.equal(added.states[knob[0]-1].controls[8],7638);
  assert.ok(bad.error);
  assert.deepEqual(added,unchanged);

  const cmds=['unpack '+s.sqc,'pack','play','advance '+s.length];
  const player=await require('../build/engine.js')();
  const answers=native('build/replay',cmds);
  for (const [i,cmd] of cmds.entries()) {
    const w=scoreCall(player,cmd,1);
    answers[i].stats?.pop(); w.stats?.pop();
    assert.deepEqual(answers[i],w);
  }
  assert.equal(answers[1].hex,s.sqc);
  const delivered=[...actions(answers.at(-1))];
  assert.ok(delivered.every(e=>e.track==null || e.track===0));
  assert.deepEqual(delivered.filter(e=>e.frame===249600).map(e=>e.kind),['parameter','off','on']);
  const projected=delivered.map(e=>e.track!=null?
    [e.frame,e.status&15,e.status,e.a,e.b,e.source]:[e.frame,f.kinds.indexOf(e.kind),e.target,e.value]);
  assert.deepEqual(projected,s.rows.map(signal));

  const trace=['run,id,frame,absoluteFrame,scoreTick,kind,source,slot1,fx1,group,pan,held,guestA,guestB'];
  const names=a=>a.map(k=>k[2]+'@'+k[4]).join('+');
  function report(name,rows,states) {
    rows.forEach((r,i)=>{
      const v=states[i], c=v.controls;
      trace.push([name,r[0],r[1],r[1]+s.start,r[2],f.kinds[r[4]]||'midi',r[12],
        c[1],c[2],c[3],c[8],names(v.held),names(v.guestA),names(v.guestB)].join(','));
    });
  }
  report('replay',reset.rows,reset.states);
  const observed=both([f.restore(f.project(s),f.csv(suffix))])[0];
  assert.deepEqual(observed.states.at(-1),jump.live);
  report('jump',suffix,observed.states);
  output('start.json',JSON.stringify(f.project(s),null,2)+'\n');
  output('take.csv',f.csv(s.rows));
  output('take.sqc',Buffer.from(s.sqc,'hex'));
  output('trace.csv',trace.join('\n')+'\n');
  const reopened=both([f.restore(JSON.parse(read('start.json')),read('take.csv'))])[0];
  assert.deepEqual(state(reopened),state(s));
  console.log('Afterimage · native/WASM, eight window sizes, 49 R04 callbacks and 14 R05 writes.');
  console.log('60 deliveries recovered and reloaded. 3 held in, 1 held out. SQC1 matches frames and values.');
  console.log('Short, missing and 14 overwritten rows surfaced. Live jump delivered only 5 MIDI events.');
}
verify().catch(e=>{console.error(e);process.exitCode=1;});
