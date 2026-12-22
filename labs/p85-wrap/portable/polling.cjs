// The released take polls every four milliseconds. Capture its actual
// calls without altering the renderer, clock or performance code.
const fs=require('node:fs'),assert=require('node:assert/strict');
require('../wrap.js');
const polled=[];
globalThis.PianoWrap=class extends PianoWrap {
  constructor(profile,emit,now) {
    super(profile,(kind,...args)=>{
      if(kind==='note') polled.push([now()*48,...args]);
      emit(kind,...args);
    },now);
  }
};
const cwd=process.cwd();
process.argv[2]=cwd+'/out/poll.wav';
process.chdir('..');require('../render.cjs');process.chdir(cwd);
const exact=fs.readFileSync('out/take.txt','utf8').trim().split('\n').map(l=>l.split(' ').map(Number));
assert.equal(exact.length,polled.length);
let max=0, maxOn=0, maxOff=0;
for(let i=0;i<exact.length;i++) {
  assert.deepEqual(exact[i].slice(1),polled[i].slice(1));
  const diff=Math.abs(exact[i][0]-polled[i][0]);
  max=Math.max(max,diff);
  if(exact[i][3]) maxOn=Math.max(maxOn,diff);else maxOff=Math.max(maxOff,diff);
}
const a=fs.readFileSync('out/performance.wav'),b=fs.readFileSync('out/poll.wav');
let power=0;
for(let i=44;i<a.length;i+=2)power+=(a.readInt16LE(i)-b.readInt16LE(i))**2;
console.log('Original 4 ms poll:',exact.length,'matching note events, max attack delta',maxOn,'frames, release delta',maxOff,'frames. PCM difference RMS',(Math.sqrt(power/((a.length-44)/2))/32768).toFixed(6),'FS');
assert.ok(max<=384);
