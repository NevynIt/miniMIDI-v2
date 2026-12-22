const assert = require('node:assert/strict');
require('./wrap.js');

const events = [];
const p = {first:21,count:88,pedals:3,recordPedal:true,modifier:67,sustain:64,middle:66,
  split:60,lower:1,upper:2,transpose:[0,0]};
const w = new PianoWrap(p, (...args) => {
  if (!['change', 'message'].includes(args[0])) events.push(args);
});
const down = n => w.input(144, n, 99);
const up = n => w.input(128, n, 40);
const tap = n => { down(n); up(n); };
const cc = (n,v) => w.input(176,n,v);

down(77);
cc(67,127);
for (let n=48; n<72; n++) assert.equal(w.role(n),'');
tap(23);
tap(82);
tap(89); // reserved value, does not reassign the upper voice
up(77);
tap(60);
down(21);
cc(67,0);
w.input(144,21,0);
assert.deepEqual(events.splice(0), [
  ['note',2,77,99], ['note',2,77,0], ['note',2,61,99], ['note',2,61,0]
]);

w.modifier(true);
down(22);
tap(47);
up(22);
tap(77);
tap(79);
assert.equal(p.lower,2);
assert.equal(p.transpose[0],-12);
tap(47);
tap(80);
tap(47);
assert.equal(p.lower,1);
assert.deepEqual(p.transpose,[0,1]);
cc(64,64);
cc(66,90);
cc(66,127);
down(48);
w.reset();
assert.deepEqual(events.splice(0), [
  ['sustain',127], ['transport',93], ['note',1,48,99],
  ['note',1,48,0], ['sustain',0]
]);

p.pedals=0;
cc(64,127);
cc(67,127);
cc(66,127);
assert.equal(w.active,false);
p.first=48;
p.count=25;
w.modifier(true);
tap(68);
tap(69);
tap(60);
assert.deepEqual(events, [
  ['note',2,61,99], ['note',2,61,0]
]);
for (p.count=25; p.count<=88; p.count++) {
  const labels = Array.from({length:p.count}, (_,i) => w.role(p.first+i));
  assert.equal(labels.filter(x=>!x).length >= Math.min(24,p.count-14),true);
  for (const label of ['Lower','Upper','Store','Preset 1','Voice +','−12'])
    assert.ok(labels.includes(label));
}
events.length = 0;
w.reset();
down(60);
w.input(144,60,102,1);
assert.equal(w.held.size,2);
up(60);
assert.equal(w.held.size,1);
w.reset();
assert.deepEqual(events.map(e=>e[3]),[99,0]);
Object.assign(p,{first:21,count:88,split:60,transpose:[0,0],pedals:2});
events.length=0;
cc(67,127);
tap(23);
down(83);
tap(90); // G major
up(83);
down(65);
down(22); tap(24); up(22);
down(83); tap(84); up(83);
assert.deepEqual(p.scales,[-1,0]);
up(65);
tap(60);
tap(24);
assert.deepEqual(p.scales,[-1,6]);
tap(53);
tap(65);
assert.deepEqual(events.map(e=>e[2]),[66,66,60,60,53,53,66,66]);
for(p.count=25;p.count<=88;p.count++){
  const notes=Array.from({length:p.count},(_,i)=>21+i);
  down(notes.find(n=>w.role(n)==='Scale'));
  assert.ok(notes.filter(n=>!w.role(n)).length>=Math.min(24,p.count-13));
  for(let i=0;i<12;i++){
    tap(notes.find(n=>w.role(n)==='Value '+i));
    assert.equal(p.scales[1],i);
  }
  up(notes.find(n=>w.role(n)==='Scale'));
}
console.log('Piano Wrap tests passed');
