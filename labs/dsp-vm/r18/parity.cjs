"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const out = path.resolve(__dirname, "../build-r18/results");
const rows = fs.readFileSync(path.join(out, "trials.csv"), "utf8").trim().split("\n");
const frame = 288000, count = 2400;
require("../build-r18/r18.js")().then(m => {
  const read = i => m._read_edit(i) >>> 0;
  const draft = (i, n) => m.ccall("assemble_edit", "string", ["number", "string"],
    [i, m.UTF8ToString(m._source(n))]);
  const check = addr => assert.equal(m.UTF8ToString(addr), "");
  const pair = () => [read(2),read(3)];
  const step = () => {
    const ptr = m._audio_block(1);
    assert.ok(ptr);
    return ptr;
  };
  m._restart();
  const original = pair();
  const edited = [4217160770,470606157];
  assert.deepEqual(original,[2565273110,1649240416]);
  const results = ["mask,policy,pcm_fnv32,activePayload,stagedPayload,peakPayload,renderHeapOps,transferBytes"];
  for (const mask of [1,2,3]) {
    const part = ["","A","X","AX"][mask];
    for (const [mode, policy] of ["new","copy","fade","reference"].entries()) {
      m._restart();
      assert.equal(draft(0,1),"");
      assert.equal(draft(1,3),"");
      assert.deepEqual([read(4),read(5)],edited);
      if (mode<3) {
        check(m._stage_edit(mask));
        assert.equal(read(9),1);
        check(m._schedule_edit(frame,mode,0));
      }
      let hash=2166136261;
      for(let block=0;block<count;block++){
        const ptr=step();
        for(const byte of m.HEAPU8.subarray(ptr, ptr+256)) hash = Math.imul(hash ^ byte, 16777619)>>>0;
      }
      const actual=hash.toString(16).padStart(8,"0");
      const expected=rows.find(line=>line.startsWith(["score",part,policy,""].join(","))).split(",")[3];
      assert.equal(actual,expected,part+" "+policy);
      assert.equal(read(21),0);
      assert.equal(read(1),0);
      results.push([part,policy,actual,read(22),read(24),read(20),read(21),read(23)].join(","));
      if(mode<3){
        assert.equal(read(12),frame);
        assert.equal(read(13),1);
        assert.deepEqual(pair(),original.map((v,i)=>mask&(1<<i)?edited[i]:v));
        check(m._schedule_edit(read(0),mode,1));
        step();
        assert.deepEqual(pair(),original);
        assert.equal(read(17),1);
        assert.equal(read(21),0);
      }
    }
  }
  fs.writeFileSync(path.join(out,"wasm.csv"),results.join("\n")+"\n");
  const history=["iteration,before,after,peak,heapOps"];
  m._restart();
  for(let i=0;i<10;i++){
    const before=read(24);
    assert.equal(draft(0,1-i%2),"");
    assert.equal(draft(1,3-i%2),"");
    check(m._stage_edit(3));
    check(m._schedule_edit(read(0),1,0));
    step();
    assert.equal(read(21),0);
    history.push([i+1,before,read(24),read(20),read(21)].join(","));
    if(i>2) assert.equal(read(24),before);
  }
  fs.writeFileSync(path.join(out,"repeated.csv"),history.join("\n")+"\n");
  console.log("WASM matched native in 12 runs and restored 9 pairs of IDs. Ten edits plateaued.");
}).catch(e=>{ console.error(e);process.exitCode=1; });
