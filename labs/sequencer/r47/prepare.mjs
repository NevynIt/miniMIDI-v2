// Read the completed handoff by object ID. No sibling working tree or network.
import fs from 'node:fs';
import {resolve,join} from 'node:path';
import {execFileSync} from 'node:child_process';
import {pathToFileURL} from 'node:url';
import {createHash} from 'node:crypto';
import assert from 'node:assert/strict';

const commit = 'a26b3941703abfce9aa8b159f024fb93729b49cc';
const out = resolve('build/r47'), dir = join(out,'mmedia');
fs.mkdirSync(join(dir,'src'),{recursive:true});
fs.mkdirSync(join(dir,'r46'),{recursive:true});
for (const path of ['LICENSE','package.json','r46/pack.mjs','r46/project.js','r46/originals.js',
  'r46/manifest.json','r46/render.js','r46/set.mmi','r46/events.json','r46/setup.lua','r46/song.sqc',
  'src/indexer.js','src/sampler.js','src/samples.js','src/sampler-wasm.js']) {
  fs.writeFileSync(join(dir,path),execFileSync('git',['show',commit+':labs/mmedia/'+path]));
}
const load = name => import(pathToFileURL(join(dir,'r46',name)));
const {readPack,writePack} = await load('pack.mjs');
const {verify} = await load('project.js');
const root = process.argv[2] || fs.mkdtempSync(join(out,'source-'))+'/NIGHT 8';
if (!process.argv[2]) await writePack(root);
const files = readPack(root);
const {project,events} = await verify(files);
const binary = async path=>Buffer.from(await files.get(path).arrayBuffer());
const score = await binary(project.song.path);
const hash = data=>createHash('sha256').update(data).digest('hex');
assert.equal(hash(score),'3bdd300e6d0863c502bb04c392a29a501af18e3c999672b25fd138e2e0237e41');
assert.equal(hash(await binary('manifest.json')),'5fccaf56ff3bc30f340f7169ccac3145d8a59688c1da931f424b7cf554830c21');
assert.equal(hash(await binary('events.json')),'835c6585c1a1668b79dbaf963bf7c12d5cc9c9d512238d227282e4feca59e79e');
assert.deepEqual(project.settings,{clock:'internal',clockSend:false,remoteTransport:false,
  recordStart:'play',keys2:'direct',monitorInputs:'musical',recordInputs:'musical',
  playOnLoad:false,armOnLoad:false});
assert.equal(project.song.frameRate,48000);
assert.equal(project.song.ticksPerQuarter,2880000);
assert.equal(project.song.tempoMilliBpm,125000);
assert.equal(events.length,350);
fs.writeFileSync(join(out,'events.json'),JSON.stringify(events));
fs.writeFileSync(join(out,'pack-path'),root);
// The interactive preview reads these same mono samples, without a live device or sampler VM.
const sf = await binary('Keys/Reed.sf2');
const pos = sf.indexOf('smpl');
assert.ok(pos>0);
const samples = {reed:sf.subarray(pos+8,pos+8+sf.readUInt32LE(pos+4)).toString('base64'),
  halo:(await binary('Bells/Chime.wav')).subarray(44).toString('base64')};
for (const p of project.kit.pads) samples[p.key]=(await binary(p.path)).subarray(44).toString('base64');
fs.writeFileSync(join(out,'preview.json'),JSON.stringify(samples));
fs.writeFileSync(join(out,'score.hpp'),'#pragma once\nconstexpr unsigned char night8[] = {' +
  [...score].join(',')+'};\n');
console.log(project.name,files.size,'files ·',score.length,'SQC1 bytes ·',events.length,'MIDI events');
