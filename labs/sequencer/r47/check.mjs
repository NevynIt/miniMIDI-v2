// Compare every applied state and delivery from two builds, then independently
// check timing against R46 and Jill's recording and transport decisions.
import fs from 'node:fs';
import {spawnSync} from 'node:child_process';
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import engine from '../build/r47/player.js';
import {readPack} from '../build/r47/mmedia/r46/pack.mjs';
import {verify} from '../build/r47/mmedia/r46/project.js';
import {render} from '../build/r47/mmedia/r46/render.js';

const wasm = await engine(), out='build/r47/';
const hz=48000, bar=92160, end=8*bar, quarter=2880000;
const input = await verify(readPack(fs.readFileSync(out+'pack-path','utf8')));
const digest = a=>createHash('sha256').update(a).digest('hex');
const update = process.argv.includes('--record');
function fixture(name, text) {
  fs.writeFileSync(out+name,text);
  if (update) fs.writeFileSync('r47/fixtures/'+name,text);
  assert.equal(digest(fs.readFileSync('r47/fixtures/'+name)),digest(text),name+' changed');
}
let comparisons = 0;
function run(commands) {
  const p=spawnSync(process.env.R47_RUN || out+'run',[],{
    input:commands.join('\n')+'\n',encoding:'utf8',maxBuffer:32<<20});
  assert.equal(p.status,0,p.stderr.slice(0,512));
  const rows=p.stdout.trimEnd().split('\n');
  assert.equal(rows.length,commands.length);
  return commands.map((c,i)=>{
    const web=wasm.ccall('run','string',['string'],[c]);
    assert.ok(rows[i]===web, 'Native/WASM disagreement at '+i+' '+c);
    ++comparisons;
    return JSON.parse(web);
  });
}
function timed(name,actions) {
  let prev=0;
  const lines=[], index=[];
  for(const [f,c] of actions){
    assert.ok(f>=prev);
    if(f>prev) lines.push('advance '+(f-prev));
    index.push(lines.length);
    lines.push(c);
    prev=f;
  }
  if (!update) {
    const saved=spawnSync(process.execPath,['r47/replay.mjs',name],{encoding:'utf8'});
    assert.equal(saved.status,0,saved.stderr);
    assert.deepEqual(saved.stdout.trimEnd().split('\n'),lines);
  }
  const states=run(lines);
  return {states,points:index.map(i=>states[i])};
}
const field=(rows,key)=>rows.flatMap(r=>r[key]);
const incoming = (source,status,a=0,b=0)=>['midi',source,status,a,b].join(' ');
const keys=[50,53,57];
const triad=keys.map(k=>incoming(0,144,k,74));
const boot=run(['boot 0',incoming(1,248),incoming(1,250),incoming(1,251),incoming(1,252),
  incoming(1,242,16),'advance 100000']);
for(const x of boot){
  assert.deepEqual([x.frame>=0,x.running,x.tick,x.clock,x.armed,x.midi.length,x.pulses.length],
                   [true,0,0,0,-3,0,0]);
}
assert.deepEqual(boot[0].settings,{recordStart:'play',follow:-1,remote:-1,send:0,monitor:7,record:7});
const dry=run(['boot 1','play','advance '+end,'keep']);
const reference=dry[2].midi.map(m=>m.slice(0,5));
assert.deepEqual(reference,input.events);
assert.deepEqual(dry[2].cues,[[0,0,125000]]);
assert.deepEqual(dry[2].bars,Array.from({length:8},(_,i)=>[(i+1)*bar,4*(i+1)*quarter,i+1]));
assert.equal(dry[2].pulses.length,0);
assert.equal(dry[3].take.length,351);
assert.deepEqual(dry[3].take.slice(1).map(r=>[r[1],...r.slice(3,7)]),reference);
for(const n of [1,32,48,64,127,4096]){
  const result=run(['boot 1','play','advance '+end+' '+n,'keep']);
  assert.deepEqual(result,dry);
}
// Feed the actual replay to R46's sampler and Ember. No device or playback.
const rendered=await render({...input,events:reference});
const pcmHash=digest(rendered.pcm[0]);
assert.equal(pcmHash,'104d387fbc025ba55ab19858d317c6deb0e2fc9a0259c2eaac3f149ce7d84625');
assert.equal(digest(rendered.pcm[1]),pcmHash);
if (!process.env.R47_RUN) {
  // Render the verified song for comparison without opening an audio device.
  const wave = Buffer.alloc(44+4*end);
  wave.write('RIFF');
  wave.writeUInt32LE(wave.length-8,4);
  wave.write('WAVEfmt ',8);
  wave.writeUInt32LE(16,16);
  wave.writeUInt16LE(1,20);
  wave.writeUInt16LE(2,22);
  wave.writeUInt32LE(hz,24);
  wave.writeUInt32LE(hz*4,28);
  wave.writeUInt16LE(4,32);
  wave.writeUInt16LE(16,34);
  wave.write('data',36);
  wave.writeUInt32LE(4*end,40);
  for (let i=0;i<end;i++) {
    wave.writeInt16LE(rendered.pcm[0][i],44+4*i);
    wave.writeInt16LE(rendered.pcm[1][i],46+4*i);
  }
  fs.writeFileSync(out+'night8.wav',wave);
}
console.log('NIGHT 8 · 350 rows plus tempo. 737280 frames through R46 sampler + Ember matched on both channels.');

const replay={format:'miniMIDI.r47.v1',pack:'NIGHT 8',commit:'a26b3941703abfce9aa8b159f024fb93729b49cc',
  hz,quarterTicks:quarter,barFrames:bar,endExclusive:end,
  sources:['computer','APC keys','aux','panel (excluded)'],target:[3,0],
  columns:['frame','track','status','a','b','source','port'],score:dry[2].midi,
  bars:dry[2].bars,pcm16lePerChannel:pcmHash,runs:{}};
function save(name, actions, result) {
  replay.runs[name]={actions:actions.map(([frame,command],i)=>{
    const p=result.points[i];
    assert.equal(p.frame,frame);
    const {tick,result:status,running,armed,recording,revision,clock,bpm,halo,pending,panic}=p;
    return {frame,command,tick,status,running,armed,recording,revision,clock,bpm,halo,pending,panic};
  }),monitor:field(result.states,'midi').filter(x=>x[6]===4),
    recorded:result.points.at(-1).rows,kept:result.points.at(-1).take,
    opening:result.points.at(-1).opening,startFrame:result.points.at(-1).startFrame,
    barFrames:result.points.at(-1).barFrames};
}

for(const first of [false,true]) {
  const actions=[[0,'boot 0'],[0,'settings '+Number(first)+' -1 -1 0 5 3'],
    [0,incoming(0,176,64,127)],[0,'record'],[1,incoming(3,144,61,101)],
    [2,incoming(0,128,50)],[3,incoming(0,144,50,0)],[4,incoming(0,176,1,112)],
    [5,incoming(0,248)],[6,incoming(0,192,1)],[7,incoming(2,144,40,89)],
    [99,incoming(2,128,40)],[100,'read']];
  if(!first) actions.push([119,incoming(1,144,67,35)],[121,incoming(1,128,67)],[480,'play']);
  const hit=12000, origin=first?hit:480, finish=origin+end;
  for(const c of triad) actions.push([hit,c]);
  actions.push([hit,incoming(1,144,50,33)],[hit+17,incoming(1,128,50)],
    [hit+124,incoming(0,176,1,80)],[hit+4800,incoming(0,176,64,0)]);
  for(const k of keys) actions.push([hit+8651,incoming(0,128,k)]);
  actions.push([hit+9300,'record'],[finish-1,'keep'],[finish,'keep']);
  const result=timed(first?'firstNote':'play',actions), done=result.points.at(-1);
  assert.deepEqual([result.points[12].armed,result.points[12].running,result.points[12].rows.length],[3,0,0]);
  assert.equal(result.points.at(-2).result,7);
  assert.deepEqual([done.recording,done.result,done.length,done.rows.length,done.take.length],[-1,0,end,10,10]);
  assert.equal(done.opening.pedal[0],1);
  assert.equal(done.startFrame,origin);
  assert.deepEqual(done.barFrames,Array.from({length:9},(_,i)=>i*bar));
  const rest=first?0:11520;
  const gestures=done.rows.map(r=>r.slice(0,5));
  assert.deepEqual(gestures.slice(0,4),[...keys.map(k=>[rest*125,144,k,74,0]),[rest*125,144,50,33,1]]);
  assert.equal(gestures[4][0],(rest+17)*125);
  assert.deepEqual(done.take.map(r=>[r[1]*125,...r.slice(4,8)]),gestures);
  const echo=field(result.states,'midi').filter(m=>m[0]===hit && m[6]===4);
  assert.deepEqual(echo.map(m=>m.slice(2,6)),keys.map(k=>[144,k,74,0]));
  assert.deepEqual(field(result.states,'midi').filter(m=>m[6]===0)
    .map(m=>[m[0]-origin,...m.slice(1,5)]),reference);
  save(first?'firstNote':'play',actions,result);
}
console.log('Play · 11520-frame rest. First note · D–F–A + a second D exactly once at tick zero. Pedal, unison, two independent routes and 17-frame release passed.');

// An explicit Play overrides the wait for a note. While running, Record
// toggles immediately. Stop, Panic and a second arm press disarm.
const armed=run(['boot 0','settings 1 -1 -1 0 7 7','record','play','advance 7',triad[0],
  'settings 0 -1 -1 0 7 7','record','record','advance 9',triad[1],'record','stop',
  'record','record','record','stop','record','panic','play',triad[2],'resume','play']);
assert.equal(armed[5].rows[0][0],875);
assert.equal(armed[6].result,6);
assert.equal(armed[6].settings.recordStart,'firstNote');
assert.deepEqual(armed[10].rows.map(r=>r[0]),[875,2000]);
for(const id of [14,16,18]) assert.equal(armed[id].armed,-3);
assert.deepEqual(armed.slice(18).map(s=>s.running),[0,0,0,0,1]);
assert.deepEqual(armed[20].midi,[]);
assert.equal(run(['boot 0','settings 0 -1 -1 0 7 0','record']).at(-1).result,3);
assert.equal(run(['boot 0','settings 0 -1 -1 0 7 15']).at(-1).result,3);
assert.equal(run(['boot 0','settings 0 1 -1 2 7 7']).at(-1).result,3);
const manual=run(['boot 0','settings 1 -1 -1 0 7 7','record',triad[0],
  'advance 117','midi 0 128 50 0','record','advance 737163','advance 118']);
assert.deepEqual(manual.at(-1).midi.filter(m=>m[1]===3).map(m=>[m[0],m[2],m[3]]),
  [[737280,144,50],[737397,128,50]]);
assert.deepEqual(run(['boot 0','play','advance 737281','stop','play','advance 11521'])
  .at(-1).midi.map(x=>x[3]),[0,50,53,57]);

// External transport and clock are separate opt-ins. Position operates in
// sixteenths. A remote Stop parks the head, Continue never rewinds.
const remoteActions=[[0,'boot 0'],[0,'settings 0 -1 1 0 7 7'],[0,incoming(0,250)],
  [7,incoming(1,250)],[11909,incoming(0,252)],[12007,incoming(1,252)],
  [24000,incoming(0,251)],[24100,incoming(1,251)],[24200,incoming(1,252)],
  [24200,incoming(0,242,16)],[24200,incoming(1,242,16)],
  [25000,incoming(1,251)],[25100,incoming(1,250)],[25120,'record'],
  [25140,incoming(1,252)],[25140,'record'],[25145,incoming(1,252)]];
const remote=timed('remote',remoteActions);
save('remote',remoteActions,remote);
const rp=remote.points;
assert.deepEqual(rp.slice(2,8).map(x=>x.running),[0,1,1,0,0,1]);
assert.equal(rp[6].tick,1500000);
assert.deepEqual(rp.slice(8,13).map(x=>x.tick),[1512500,1512500,4*quarter,4*quarter,0]);
assert.deepEqual([rp[14].recording,rp[16].armed],[-1,-3]);
const pulses=run(['boot 0','settings 0 -1 -1 5 7 7','advance 20000','play','advance '+end+' 127','stop','advance 2000']);
assert.deepEqual(pulses[4].pulses, Array.from({length:768},(_,i)=>[20000+i*960,5]));
assert.equal(field(pulses,'pulses').length,768);

// Simulate interruption 200 ms before the fifth downbeat, then 100 ms
// beyond. Keep one exact bar launch and re-lock at a new tempo with no chase.
const fifth=4*bar, back=fifth+4800, cut=fifth-9600;
const clockActions=[[0,'boot 0'],[0,'settings 0 2 -1 2 7 7'],[0,'play']];
for(let f=0;f<cut;f+=960) clockActions.push([f,incoming(2,248)]);
clockActions.push([cut,'scene 1'],[cut+7201,'read'],[fifth,'read'],[fifth+1,'read'],
  [fifth+1,incoming(1,248)],[fifth+1,incoming(2,252)]);
for(let i=0;i<36;i++) clockActions.push([back+i*1200,incoming(2,248)]);
clockActions.push([back+43200,'read'],[back+43200,'one'],[back+43201,'read']);
const clock=timed('clock',clockActions), points=clock.points;
const at=frame=>points.find(x=>x.frame===frame);
assert.equal(at(6720).clock,1);
assert.deepEqual([at(cut).pending,at(cut+7201).clock,at(fifth).halo,at(fifth).pending],[1,2,0,1]);
assert.deepEqual([at(fifth+1).halo,at(fifth+1).pending,at(fifth+1).clock],[1,-3,2]);
assert.deepEqual(field(clock.states,'notices').filter(x=>x[2]===0),[[fifth,at(cut).id,0]]);
assert.deepEqual(field(clock.states,'bars').slice(0,4),dry[2].bars.slice(0,4));
assert.equal(at(back+5*1200).clock,2);
assert.equal(at(back+6*1200).clock,1);
assert.equal(at(back+7*1200).bpm,122500);
assert.deepEqual([points.at(-3).clock,points.at(-3).bpm,points.at(-3).running],[1,100000,1]);
assert.equal(points.at(-2).tick% (4*quarter),0);
assert.equal(points.at(-1).tick,points.at(-2).tick+100);
for(let i=1;i<points.length;i++){
  const delta = points[i].tick-points[i-1].tick;
  assert.ok(delta>=0);
  if(clockActions[i][1]!=='one') assert.ok(delta<=125*(points[i].frame-points[i-1].frame));
}
const outPulses=field(clock.states,'pulses');
assert.ok(outPulses.every(([frame,mask],i)=>mask===2 && (!i||frame>outPulses[i-1][0])));
const locked=run(['boot 0','settings 0 2 -1 0 7 7',...Array.from({length:20},
 ()=>[incoming(2,248),'advance 1200']).flat(),'play','advance 1']);
assert.deepEqual([locked.at(-3).running,locked.at(-3).clock,locked.at(-1).bpm,locked.at(-1).clock],[0,1,100000,1]);
replay.clock={port:2,outMask:2,firstPulse:0,period:960,dropAt:cut,returnAt:back,newPeriod:1200,
  countAfterReturn:36,actions:clockActions.filter(([,a])=>a!==incoming(2,248)),
  checkpoints:points.filter((x,i)=>clockActions[i][1]!==incoming(2,248)).map(x=>
    [x.frame,x.tick,x.clock,x.bpm,x.halo,x.pending]),launch:field(clock.states,'notices')};
console.log('Clock · 768 pulses, opted-in ports, remote position and Continue. Single launch at',fifth,'through clock loss. Recovery eased to 100 BPM.');

// The first routed attack may be barely audible. It still starts the deck.
const pickup=run(['boot 0','settings 1 -1 -1 0 7 7','record','advance 579',
  incoming(0,144,65,1),'advance 1',incoming(0,128,65)]);
assert.equal(pickup[4].running,1);
assert.deepEqual(pickup.at(-1).rows.map(r=>r.slice(0,5)),[[0,144,65,1,0],[125,128,65,0,0]]);

// Forget to arm. Ask in bar ten. A key and pedal held over the first cut
// belong in the opening, their releases in the take, the new attack in neither.
const rollingActions=[[0,'boot 0'],[0,'play'],[bar-2,incoming(1,144,62,1)],
  [bar-2,incoming(1,176,64,127)],[bar+17,incoming(1,128,62)],[bar+54,incoming(1,176,64,0)],
  [bar+end,incoming(1,144,60,41)],[bar+end+120,'keep']];
const rolling=timed('rolling',rollingActions), cutTake=rolling.points.at(-1);
assert.equal(cutTake.startFrame,bar);
assert.deepEqual(cutTake.rows,[]);
assert.deepEqual(cutTake.opening.held,[[bar-2,144,62,1,1,0,4]]);
assert.equal(cutTake.opening.pedal[1],1);
assert.deepEqual(cutTake.take.map(r=>[r[1],...r.slice(4,8)]),[[17,128,62,0,1],[54,176,64,0,1]]);
save('rolling',rollingActions,rolling);
console.log('Unarmed · bars 2–9 kept. Held note and pedal at the cut, releases at +17 and +54 frames.');

// A deliberately merged band tap records all 350 callbacks and the tempo.
// New moves in the uncompleted ninth bar can evict older rows, never the saved copy.
const keepActions=[[0,'boot 1'],[0,incoming(1,144,62,70)],[0,'play'],[130,incoming(1,128,62)],
  [21517,incoming(2,176,1,112)],[end-1,'keep'],[end,'keep'],
  [end,'move 4 12000'],[end,'revert'],[end+3,incoming(1,144,66,100)],[end+4,'keep']];
const kept=timed('keepEight',keepActions);
const k=kept.points;
assert.equal(k[5].window,1);
assert.equal(k[6].length,end);
assert.deepEqual(k[6].opening.held,[[0,144,62,70,1,0,4]]);
assert.equal(k[6].take.length,353);
assert.deepEqual(k[6].take,k[8].take);
assert.deepEqual(k[6].take,k[10].take);
assert.equal(k[7].take.find(r=>r[0]===4)[1],12000);
save('keepEight',keepActions,kept);
const stress=run(['boot 1','play','advance '+end,'keep',...Array.from({length:161},
  (_,i)=>incoming(0,176,1,i%128)),'keep',incoming(0,176,1,112),'keep','gap','keep']);
assert.deepEqual(stress.at(-5).take,stress[3].take);
assert.equal(stress.at(-5).result,0);
assert.deepEqual([stress.at(-3).window,stress.at(-3).result,stress.at(-3).lost],[3,8,1]);
assert.equal(stress.at(-1).window,2);
for(const i of [-3,-1]) assert.deepEqual(stress.at(i).take,stress[3].take);
replay.overflow={capacity:512,required:351,extraAllowed:161,firstLossAt:162,oldTakePreserved:true};
console.log('Keep 8 · 351 rows. 161 additional moves fit, move 162 loses one. Prior take preserved on overflow and gap.');
fixture('settings.jsonl',fs.readFileSync(out+'settings.jsonl'));
fixture('replay.json',JSON.stringify(replay)+'\n');
console.log(comparisons,'native/WASM replies identical. R61 replay and Studio readback match.');
