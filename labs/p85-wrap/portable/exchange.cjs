const assert=require('node:assert/strict');
const fs=require('node:fs'),cp=require('node:child_process');
const native=input=>cp.execFileSync('out/trace',[],{input,encoding:'utf8'}).trim();
const wasm=input=>cp.execFileSync(process.execPath,['out/trace.js'],{input,encoding:'utf8'}).trim();
const setup=`0 P 21 88 3
0 L 1 0 0
0 I 144 23 90
0 I 128 23 0
0 I 144 83 90
0 I 144 90 90
0 I 128 90 0
0 I 128 83 0
0 I 144 22 90
0 I 144 24 90
0 I 128 24 0
0 I 128 22 0
0 I 144 102 90
21600 I 144 36 96
21600 I 128 36 0
27600 I 144 38 81
27600 I 128 38 0
27600 I 128 102 0
28000 R 0 0 0
28000 X 0 0 0
`;
const bytes=native(setup).split('\n').at(-1);
assert.equal(bytes,wasm(setup).split('\n').at(-1));
const play=`0 Y ${bytes.length/2} 0 0
${bytes}
0 X 0 0 0
0 I 144 65 96
50 I 128 65 0
60 L 1 0 0
64 I 144 102 100
70 I 128 102 0
6130 A 0 0 0
`;
const transcript=wasm(play);
assert.equal(transcript,native(play));
assert.equal(transcript.split('\n')[0],bytes);
assert.match(transcript,/0 note 2 66 96/);
assert.match(transcript,/70 note 0 36 96/);
assert.match(transcript,/6070 note 0 37 81/);
fs.writeFileSync('out/split.p85',Buffer.from(bytes,'hex'));
console.log('Native ↔ WASM profile exchange: G major, preset 1 and recorded loop replayed after restart,',bytes.length/2,'bytes');
