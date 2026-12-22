const assert=require('node:assert/strict');
require('./wrap.js');

function rig(options={}) {
  let ms=0;
  const events=[];
  const profile={first:21,count:88,pedals:2,sustain:64,modifier:67,...options};
  const w=new PianoWrap(profile,(kind,...args)=>events.push([kind,...args]),()=>ms);
  const down=(n,v=96)=>w.input(144,n,v), up=n=>w.input(128,n,0);
  const tap=n=>{down(n);up(n);};
  const wait=dt=>{ms+=dt;w.advance();};
  const command=(n,digit)=>{down(n);tap(84+digit);up(n);};
  const read=kind=>events.filter(e=>e[0]===kind).map(e=>e.slice(1));
  const clear=()=>events.length=0;
  w.input(176,67,127);
  return {w,p:profile,wait,down,up,tap,command,read,clear};
}

// The original positions, including 12–15 which normally operate the arp.
{
  const {w,p,down,up,tap,command,read,clear,wait}=rig();
  for(let n=21;n<=108;n++) assert.equal(w.role(n)==='',n>=48&&n<=71);
  for(let i=0;i<16;i++) {
    command(73,i);assert.equal(p.channels[0],i);
    command(74,i);assert.equal(p.banks[0],i);
    command(72,i);assert.equal(p.outputs[0],i);
  }
  assert.deepEqual(p.arpOn,[false,false]);
  command(72,2);
  down(75);tap(86);wait(90);tap(86);wait(90);tap(86);up(75);
  assert.equal(p.banks[0],34*16+15);
  tap(77);wait(80);tap(77);
  assert.equal(p.lower,17);
  wait(450); tap(77);wait(90);tap(77);wait(90);tap(77);
  assert.equal(p.lower,49);
  tap(76);tap(76);tap(76);assert.equal(p.lower,17);
  down(77);tap(76);up(77);assert.equal(p.lower,0);
  assert.deepEqual(read('midi').slice(-3),[[2,[191,0,4]],[2,[191,32,47]],[2,[207,0]]]);
  clear();
  down(48);w.input(176,64,127);
  command(73,5);command(72,0);up(48);w.input(176,64,0);
  const bytes=read('midi').map(e=>e[1]);
  assert.ok(bytes.some(x=>x[0]===159&&x[1]===48));
  assert.deepEqual(bytes.slice(-3),[[143,48,0],[191,64,0],[181,64,0]]);
  assert.equal(w.notes.size,0);
  command(72,1);clear();tap(48);
  assert.equal(read('note')[0][0],0);
  for(let i=0;i<24;i++) {
    p.lower=i; p.channels[0]=i%16;
    down(22);tap(24+i);up(22);
  }
  for(let i=23;i>=0;i--) {
    tap(24+i);assert.equal(p.lower,i);assert.equal(p.channels[0],i%16);
  }
}

// All compact sizes preserve a centre and expose every command group.
for(let count=25;count<88;count++) {
  const {w,p,tap,up,down}=rig({first:36,count});
  const end=36+count-8;
  const centre=()=>{ for(let i=41;i<end;i++) assert.equal(w.role(i),''); };
  centre(); tap(40);
  down(37);tap(end+7);assert.equal(p.channels[0],7);
  down(40);tap(end+7);up(40);up(37);
  assert.equal(p.channels[0],15);
  assert.equal(w.page,1);
  tap(end);assert.equal(p.arpOn[0],true);
  tap(40);centre();tap(end+1);
  assert.ok(w.running.has(0));
  for(let block=0;block<3;block++) {
    tap(40);centre();down(37);
    for(let i=0;i<8;i++) tap(end+i);
    up(37);
  }
  assert.equal(w.presets.size,24);
  tap(40);assert.equal(w.page,0);
}

for(const pedals of [0,1]) {
  const {w,down,up,wait,read}=rig({pedals});
  down(108);wait(460);up(108);
  assert.equal(w.active,true);
  down(21);down(23);up(21);up(23);
  assert.equal(w.active,false);
  assert.deepEqual(read('note'),[]);
}

// Exercise distinct stock movement and record relative phrases in all slots.
for(let i=0;i<4;i++) {
  const {w,p,tap,down,up,wait,read,clear}=rig();
  tap(97+i);tap(96);
  down(48);down(52);down(55);
  for(let j=0;j<4;j++) wait(125);
  const seq=read('note').filter(x=>x[2]).map(x=>x[1]);
  assert.deepEqual(seq,[[48,52,55,48,52],[48,52,48,55,52],[48,52,55,52,48],[48,52,55,60,64]][i]);
  up(48);up(52);up(55);
  down(97+i);wait(450);tap(48);wait(250);tap(55);up(97+i);
  assert.deepEqual(p.arpPatterns[0][i],[[0,0,96],[2,7,96]]);
  clear();down(50);wait(125);wait(125);up(50);
  assert.deepEqual(read('note').map(x=>x[1]),[50,50,57,57]);
  assert.equal(w.notes.size,0);
}

{
  const {w,p,down,up,tap,wait,read,clear,command}=rig();
  command(72,3);tap(101);clear();
  for(let n=21;n<=100;n++) tap(n);
  const gm=read('midi').filter(x=>x[1][0]===153).map(x=>x[1][1]);
  assert.deepEqual(gm,Array.from({length:61},(_,i)=>27+i));
  tap(101);command(72,0);
  for(let i=0;i<5;i++) {
    down(102+i);wait(451);tap(36+i);wait(125);tap(42);up(102+i);
    assert.deepEqual(p.beats[i],[[0,36+i,96],[1,42,96]]);
    clear();wait(125);wait(125);
    assert.ok(read('flash').some(x=>x[0]===36+i));
    tap(102+i);assert.equal(w.running.size,0);
  }
  for(let i=0;i<5;i++) tap(102+i);
  assert.equal(w.running.size,5);
  w.reset();assert.equal(w.running.size,0);
  assert.equal(w.notes.size,0);
}

{
  const {w,p,tap,down,up,wait,read,clear}=rig();
  down(107);
  [60,80,100,120,200].forEach((bpm,i)=>{tap(102+i);assert.equal(p.tempo,bpm);});
  up(107);
  assert.equal(w.click,false);
  down(108);
  for(let i=0;i<5;i++){tap(102+i);assert.deepEqual(p.meters,[i]);}
  down(102);down(103);up(103);up(102);tap(85);up(108);
  assert.deepEqual(p.meters,[0,1]);
  assert.deepEqual(p.accents.slice(0,2),[11,3]);
  down(107);tap(108);wait(500);tap(108);up(107);
  assert.equal(p.tempo,120);
  p.tempo=80;down(108);wait(460);up(108);assert.equal(p.tempo,120);
  tap(107);clear();wait(0);
  for(let s=1;s<=16;s++) wait(125);
  // 9 eighth notes plus 5 quarter notes. The second eighth is accented.
  assert.equal(read('flash').length,14);
  assert.deepEqual(read('flash').slice(0,3),[[34,106],[34,106],[34,106]]);
  tap(107);assert.equal(w.click,false);
  down(103);w.reset();wait(1000);
  assert.equal(w.running.size,0);assert.equal(w.capture,null);
}

{
  const {w,tap,down,up,wait,read,clear,p}=rig();
  down(48); down(52); tap(96); wait(10);
  tap(96); up(48);up(52);
  assert.equal(w.notes.size,0);
  assert.equal(w.chord(0).length,0);
  const hits=read('note');
  assert.equal(hits.filter(e=>e[2]).length,hits.filter(e=>!e[2]).length);
  w.control('Click',true);
  w.control('Beat 5',true);w.control('Beat 5',false);
  w.control('Click',false);
  assert.equal(p.tempo,200);
  assert.equal(w.click,false);
  assert.equal(w.running.size,0);
  clear();
  p.pedals=0;w.reset();tap(108);wait(76);
  assert.deepEqual(read('note'),[[2,108,96],[2,108,0]]);
}
console.log('Chart, 24 presets, compact layouts, MIDI, 4 arps, 5 loops, GM and layered pulses passed');
