// Feed the YD's actual timed MIDI back through R46, entirely on the host.
// This full stereo reference is different from the mono Soft Keys board test.
import fs from 'node:fs';
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import {readPack} from '../build/r47/mmedia/r46/pack.mjs';
import {verify} from '../build/r47/mmedia/r46/project.js';
import {render} from '../build/r47/mmedia/r46/render.js';

const replay=JSON.parse(fs.readFileSync('r47/fixtures/replay.json'));
const band=JSON.parse(fs.readFileSync('build/r83/board.json')).band;
const input=await verify(readPack(fs.readFileSync('build/r47/pack-path','utf8')));
assert.deepEqual(band.midi,replay.score);
assert.deepEqual(band.bars,replay.bars);
assert.deepEqual(band.cues,[[0,0,125000]]);
const events=band.midi.map(e=>e.slice(0,5));
assert.deepEqual(events,input.events);
const r=await render({...input,events});
const wave=fs.readFileSync('build/r47/night8.wav');
assert.equal(wave.length,44+4*replay.endExclusive);
for(const [channel,pcm] of r.pcm.entries()) {
  const sha=createHash('sha256').update(pcm).digest('hex');
  assert.equal(sha,replay.pcm16lePerChannel);
  for(let i=0;i<pcm.length;++i)assert.equal(pcm[i],wave.readInt16LE(44+4*i+2*channel));
  console.log('YD events → R46 host channel',channel,pcm.length,'PCM16 samples',sha);
}
