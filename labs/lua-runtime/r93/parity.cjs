"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const fixture = file => fs.readFileSync("r93/results/"+file, "utf8");

async function check(){
  const m = await require("../build-r93/wasm/recall.js")({noInitialRun:true});
  const script=m.cwrap("script","string",["number"]);
  const bind=m.cwrap("bindPads","string",["string","string"]);
  const replay=m.cwrap("runPad","string",Array(6).fill("number"));
  const scene=fixture("snapshot.lua"), macro=fixture("macro.lua");
  assert.equal(m._example(),11);
  assert.equal(script(0),scene);
  assert.equal(script(1),macro);
  assert.equal(bind(scene,macro),"");
  // A bad replacement cannot erase the previous pair or leak a job.
  for (const bad of ["while true do end", "return 1", "mm.patch.at(0,'link','gone')", "mm.patch.at(0,'main',true); mm.patch.at(4096,'link','USB')"]){
    assert(bind(scene,bad));
    assert.equal(m._heldLua(),0);
  }
  const [header,...expected]=fixture("trace.csv").trimEnd().split("\n");
  const cases=[...new Set(expected.map(line=>line.split(",")[0]))];
  let checked=0;
  for (const [i,name] of cases.entries()){
    for(const [p,mode] of ["snapshot","macro"].entries()){
      const [columns,...rows]=replay(p,i,0,0,2199,0).split("\n");
      assert.equal(columns,header);
      assert.equal(rows.length,128);
      for(const row of expected.filter(line=>line.startsWith(name+","+mode+","))){
        assert.equal(rows[Number(row.split(",")[2])-2144],row);
        checked++;
      }
      assert.equal(m._heldLua(),0);
    }
  }
  assert.equal(checked,expected.length);
  assert.equal(m._startTake(),10);
  for(const field of [2,8,4,1,1,4,8,2]) assert(m._change(field)>=0);
  assert.equal(m._change(1),-1);
  assert.equal(bind(script(0),script(1)),"");
  for (let pad=0;pad<2;pad++){
    const last=replay(pad,0,0,0,2199,0).split("\n").at(-1).split(",");
    assert.equal(last[11],"10");
    assert.equal(last[12],pad?"9":"1");
    assert.equal(last[19],"2");
  }
  console.log(checked+" WebAssembly rows match the shared trace. Eight-step round trip passed.");
}
check().catch(e=>{console.error(e);process.exitCode=1;});
