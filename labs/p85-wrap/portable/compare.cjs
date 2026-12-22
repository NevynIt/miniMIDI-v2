// Use the unchanged c687c5a engine as the oracle. Also project the actual
// published UI onto the same gestures in feedback.cjs.
const fs=require('node:fs'),assert=require('node:assert/strict');
require('../wrap.js');
const actions=['','Lower','Store','Upper','Preset','Output','Channel','Bank low','Bank high','Voice −','Voice +','Reset pitch','−12','+12','−1','+1','Scale','Value','Arp','Arp #','Drums','Beat','Click','Meter','BPM','Time','Accent','Page','Kit −','Kit +','Drum','Silent'];
const colors=['fa918f','ffb76a','80eaca','949afa','83d7fd','eaa2ee','f7da8d','add9a5'];
const reference=[],input=[],where=[];
let t=0,w,p,group='',snapshots=0,keys=0;
function line(...parts){reference.push(parts.flat().join(' ')); where.push(group+' after '+input.at(-1));}
function push(op,a=0,b=0,c=0) {input.push([t,op,a,b,c].join(' '));}
function rig(name,first=21,count=88,pedals=3){
  if(w) reset();
  group=name;
  push('P',first,count,pedals);
  p={first,count,pedals,modifier:67,sustain:64,middle:66,recordPedal:true,
    split:first<60 && first+count>60?60:first+Math.floor(count/2)};
  w=new PianoWrap(p,(kind,...args)=>{
    if(!['change','message'].includes(kind)) line(t,kind,...args);
  },()=>t/48);
}
function advance(ms){
  const end=t+ms*48;
  while(t<end) { t=Math.min(t+24,end);w.advance(); }
  push('A');
}
function reset(){push('R');w.reset();}
function event(...args){push('I',...args);w.input(...args);w.advance();}
const down=(n,v=96,ch=0)=>event(144+ch,n,v),up=(n,ch=0)=>event(128+ch,n,0);
const tap=n=>{down(n);up(n);};
const cc=(n,v=127)=>event(176,n,v);
const value=(n,v)=>{down(n);tap(84+v);up(n);};
function latch(on){push('L',+on);w.modifier(on);}
function button(label,index,on){
  push('C',actions.indexOf(label),index,+on);
  w.control(label==='Beat'?'Beat '+(index+1):label,on);w.advance();
}
function snapshot(){
  push('S');snapshots++;
  const mask=nums=>nums.reduce((r,n)=>r|(1<<n),0);
  const preset=mask([...w.presets.keys()].map(x=>+x.slice(7)-1));
  line('S',w.hand,w.page,+w.active,+w.sustained,+w.drumming,+w.click,mask([...w.running.keys()]),
    p.split,p.drumBase,preset,
    ...[0,1].map(h=>[h?p.upper:p.lower,p.outputs[h],p.channels[h],p.banks[h],p.transpose[h],p.scales[h],+p.arpOn[h],p.arpSlot[h]]),
    p.tempo,p.meters.length,p.meters,p.accents);
}
function key(n) {
  keys++;push('K',n);
  const label=w.editing?w.role(n):'';
  let name=label,i=0;
  if(/^(Value|Preset|Arp|Beat|Accent|Time|BPM) /.test(label)){
    const [prefix,num]=label.split(' ');
    name=prefix==='Arp'?'Arp #':prefix;
    i=name==='BPM'?[60,80,100,120,200].indexOf(+num):name==='Time'?PianoWrap.meters.indexOf(num):+num-(name==='Value'?0:1);
  }
  const h=w.hand;
  let marked={Lower:!h,Upper:h,Arp:p.arpOn[h],'Arp #':i===p.arpSlot[h],Beat:w.running.has(i),
    Drums:w.drumming,Click:w.click,Preset:w.presets.has(label),Time:p.meters.includes(i),
    BPM:+label.slice(4)===p.tempo,Accent:p.meters.some(m=>p.accents[m]&(1<<i))}[name];
  if(name==='Value') marked=w.choosing?i===p.scales[h]:w.find('Output')?i===p.outputs[h]:
    w.find('Channel')?i===p.channels[h]:w.find('Bank low')?i===(p.banks[h]&15):
    w.find('Bank high')?i===((p.banks[h]>>4)&15):false;
  const rec=!!w.capture && w.capture.press.label===label;
  const shift=w.accidental(n);
  let lamp=label?'ff936b':shift?'ffda38':colors[w.track(n<p.split?p.lower:p.upper)];
  if(!label && w.kitMode) {
    i=w.drumKey(n);name=PianoWrap.drums[i-27]?'Drum':'Silent';
    if(name==='Silent') i=0;
    lamp=i?colors[i%8]:'0';
  }
  assert.notEqual(actions.indexOf(name),-1,name);
  line('K',n,actions.indexOf(name),i,shift,+!!marked,+rec,parseInt(rec?'ff3758':marked?'ffda38':lamp,16));
}
function board(){snapshot();for(let i=0;i<p.count;i++) key(i+p.first);}

rig('release pairing');
down(48);down(48,72,1);down(65);cc(67);tap(23);tap(82);tap(77);up(65);up(48);up(48,1);
cc(66);cc(66);cc(66,0);cc(64);down(60);tap(21);tap(77);snapshot();reset();

rig('mapping');latch(true);board();
for(let i=0;i<24;i++) {tap(77);advance(321);down(22);tap(24+i);up(22);snapshot();}
for(let i=23;i>=0;i--) {tap(24+i);tap(48);snapshot();}
for(let h=0;h<2;h++){
  tap(h?23:21);
  for(let i=0;i<12;i++){
    down(83);tap(84+i);board();up(83);
    for(let n=48;n<72;n++) tap(n);
  }
  for(const n of [79,79,80,81,82,78]){tap(n);tap(h?60:48);snapshot();}
}
for(const n of [72,73,74,75]){
  for(let i=0;i<16;i++){down(n);tap(84+i);board();up(n);}
}
down(75);tap(86);advance(319);tap(86);advance(99);tap(86);snapshot();up(75);
tap(77);advance(319);tap(77);advance(319);tap(77);snapshot();
advance(320);tap(76);tap(76);tap(76);snapshot();down(76);tap(77);up(76);
down(60);cc(64);value(73,5);value(72,3);down(63);cc(67,0);up(60);up(63);cc(64,0);
latch(true);tap(101);board();for(let i=21;i<=100;i++)tap(i);tap(101);value(72,1);tap(66);
reset();

for(let count=25;count<88;count++) {
  rig('compact '+count,36,count,count%4);
  const end=36+count-8;
  if(p.pedals<2){
    down(end+7);advance(449);up(end+7);advance(75);
    down(end+7);advance(450);up(end+7);
  } else cc(67);
  board();tap(38);down(end);board();tap(end+7);up(end);board();
  tap(40);board();down(37);tap(end+5);down(40);board();tap(end+6);up(40);up(37);
  tap(end);tap(end+3);tap(40);board();
  down(end+7);board();tap(end+1);down(40);tap(36);up(40);up(end+7);
  tap(end);board();tap(36);tap(38);tap(37);tap(end);
  for(let page=0;page<3;page++){
    tap(40);down(37);for(let n=end;n<end+8;n++)tap(n);up(37);board();
  }
  tap(40);down(36);tap(38);up(36);snapshot();
}
for(let h=0;h<2;h++) for(let i=0;i<4;i++) {
  rig('arp '+h+'/'+i);cc(67);tap(h?23:21);tap(97+i);tap(96);
  const root=h?60:48;
  down(root);down(root+4);down(root+7);advance(1600);
  up(root+4);up(root);up(root+7);snapshot();
  down(97+i);advance(450);board();tap(root);advance(250);tap(root+7);
  advance(125);tap(root+5);up(97+i);down(root+1);advance(2250);up(root+1);snapshot();
}
for(let i=0;i<5;i++){
  rig('beat '+i);cc(67);down(102+i);advance(449);board();advance(1);board();
  tap(36+i);advance(125);tap(42);advance(125);tap(46);up(102+i);advance(2500);tap(102+i);snapshot();
}
rig('clock');latch(true);
for(let i=0;i<5;i++){down(107);tap(102+i);board();up(107);tap(107);advance(1800);tap(107);}
down(108);down(102);down(103);up(103);up(102);tap(85);board();up(108);
down(107);tap(108);advance(500);tap(108);up(107);
down(107);tap(102);up(107);down(108);advance(450);up(108);snapshot();
tap(107);for(let i=0;i<5;i++)tap(102+i);advance(4000);reset();
button('Click',0,true);button('Beat',3,true);button('Beat',3,false);button('Click',0,false);
snapshot();reset();

// Same harmony as the original render.cjs take, clocked at exact deadlines.
rig('performance');const first=reference.length,origin=t,from=input.length;
const harmony=[[48,64,67,72],[45,60,64,69],[41,60,65,69],[43,62,67,71],[48,60,64,67]];
latch(true);tap(23);tap(96);tap(99);tap(102);tap(103);latch(false);
for(let bar=0;bar<5;bar++){
  if(bar===2){latch(true);tap(105);latch(false);}
  if(bar===4){latch(true);tap(96);tap(103);tap(105);latch(false);}
  const chord=harmony[bar];
  chord.forEach((n,i)=>down(n,i?78:94));advance(1000);
  if(bar<4){up(chord[0]);down(chord[0]+12,70);}
  advance(760);if(bar<4)up(chord[0]+12);
  advance(80);chord.forEach(n=>up(n));
  if(bar===4) {advance(159.5);t+=24;} else advance(160);
}
reset();
const output=process.argv[2]||'out';
fs.writeFileSync(output+'/actions.txt',input.join('\n')+'\n');
fs.writeFileSync(output+'/performance.txt',input.slice(from).map(s=>s.replace(/^\d+/,n=>n-origin)).join('\n')+'\n');
if(process.argv[3]==='generate') process.exit(0);
const actual=fs.readFileSync(output+'/trace.txt','utf8').trim().split('\n');
for(let i=0;i<Math.max(actual.length,reference.length);i++)
  assert.equal(actual[i],reference[i],'event '+i+' '+where[i]+'\nactual '+actual.slice(i-2,i+3).join(' | ')+'\nJS '+reference.slice(i-2,i+3).join(' | '));
console.log('Reference match:',actual.length,'rows including',keys,'key views and',snapshots,'state snapshots');
fs.writeFileSync(output+'/take.txt',actual.slice(first).filter(row=>row.includes(' note ')).map(row=>{
  const [at,,track,n,v]=row.split(' ');return [at-origin,track,n,v].join(' ');
}).join('\n')+'\n');
