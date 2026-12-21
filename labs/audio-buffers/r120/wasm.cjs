const assert = require('node:assert/strict');
const fs = require('node:fs');
const {gunzipSync} = require('node:zlib');
const createR120 = require('../build/r120/web.js');

createR120().then(m => {
  const song = gunzipSync(fs.readFileSync('r97/results/bar.s16le.gz'));
  new Uint8Array(m.HEAP16.buffer, m._r120_phrase(), song.byteLength).set(song);
  const stems = [0,1,2,3,4,5,6].map(id =>
    new Int16Array(m.HEAP16.buffer, m._r120_stem(id), 192000));
  for (const row of fs.readFileSync('r120/results/listen.txt','utf8').trim().split('\n')) {
    const [mode,invalid,wet,swell,...hashes] = row.split(' ');
    m._r120_listen(+mode, 0);
    assert.deepEqual([0,1,2].map(n=>m._r120_count(n)), [+invalid,+wet,+swell]);
    for (const [id,s] of stems.entries()) {
      const pair = [0,1].map(ch => {
        let v = 0;
        for(let i=ch; i<s.length; i+=2) v = Math.imul(v ^ s[i],16777619);
        return (v>>>0).toString(16).padStart(8,'0');
      });
      assert.equal(pair.join('/'),hashes[id]);
    }
    const original = stems.map(s => s.slice());
    for (const matrix of [1,2,3,4]) {
      m._r120_listen(+mode, matrix);
      for (let id=0; id<5; ++id) assert.deepEqual(stems[id], original[id]);
      for (let id=5; id<=6; ++id) {
        const s=stems[id], copy=original[id];
        for(let j=0; j<s.length; j+=2) {
          const l=copy[j], r=copy[j+1], avg=((l+r)/2)|0;
          assert.equal(s[j],matrix===1?r:matrix===2?l:matrix===3?0:avg);
          assert.equal(s[j+1],matrix===1?l:matrix===2?0:matrix===3?r:avg);
        }
      }
    }
  }
  console.log('R120 WASM matches 56 native channel fingerprints and all 5 bridge matrices');
}).catch(e => { console.error(e); process.exitCode = 1; });
