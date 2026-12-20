import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import make from "../build-r70/r70.mjs";

const m = await make();
const call = (fn,...args) => JSON.parse(m.UTF8ToString(fn(...args)));
const read = name => readFileSync(new URL("./results/"+name,import.meta.url),"utf8").trim();
call(m._configure,8,8,16,0);
for (let i=1;i<=5;i++) call(m._choose,i,0);
assert.equal(call(m._choose,8,0).result,1);
const ticket = call(m._choose,8,3).ticket;
assert.equal(call(m._enable,ticket,1,96,1).result,4);
assert.equal(call(m._release,ticket,1).owners[2],0);
assert.deepEqual(call(m._enable,ticket,1,96,1),JSON.parse(read("studio.json")));

const [header,...lines] = read("capacity.csv").split("\n");
assert.equal(lines.length,660);
for (const line of lines) {
    const values = line.split(",").map(Number);
    const r = Object.fromEntries(header.split(",").map((key,i)=>[key,values[i]]));
    let p = call(m._configure,r.compute,r.audio,r.guardBits,r.layout);
    assert.deepEqual(p.run,[r.noCodecLoMA,r.noCodecHiMA]);
    for (let i=1;i<=p.pairs;i++) p=call(m._choose,i,0);
    assert.deepEqual([...p.run,...p.start,...p.clock,...p.fs],
        [r.runLoMA,r.runHiMA,r.startLoMA,r.startHiMA,r.clockLoPF,r.clockHiPF,r.fsLoPF,r.fsHiPF]);
    assert.deepEqual([p.returns,p.returns3,p.gates,p.gatesNoAudio,p.feeds,p.pairs,p.setupUs,p.bytes],
        [r.returns4,r.returns3,r.gateReturns,r.gateReturnsNoPCM,r.playbackOnly,r.duplex,r.i2cAckUs,r.doubleBufferBytes]);
    if(r.audio>p.pairs) {
        const refused=call(m._choose,r.audio,0);
        assert.equal(refused.result,1);
        assert.deepEqual(refused.owners,p.owners);
        const swap=call(m._choose,r.audio,1);
        assert.equal(call(m._release,swap.ticket-1,1).result,4);
        assert.equal(call(m._release,swap.ticket,0).phase,3);
        assert.equal(call(m._enable,swap.ticket,1,96,1).owners[0],1);
    }
}
console.log("Studio command reply and 660 native rows match WASM");
