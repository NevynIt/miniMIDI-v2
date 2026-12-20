"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
global.self = {location:{href:"file:///pico.js"}};
global.postMessage = () => {};
const build = process.argv.includes("--web")?"build-r17-web":"build-r17";
const make = require("../"+build+"/full/labs/usb-descriptors/build/studio-sim/pico.js");
function play(op, dial=96) {
  assert.ok(!fs.existsSync("/tmp/minimidi-watch-20261219/STOP"));
  const p = make();
  p._storage();
  assert.ok(p._start());
  const cmd = s => p.ccall("command","string",["string","number"],[s,0]);
  const send = s => assert.equal(cmd(s),"OK",s);
  const state = () => JSON.parse(cmd("native status"));
  for (const s of ["show 1","quiet","wire 0 1","audio 2 3","master 100","quiet","native on"]) send(s);
  assert.match(cmd("native swap"),/^ERR/);
  const blocks = [];
  let live;
  for(let k=0;k<256;k++) {
    if(k===0) for(const key of [52,60,67,71]) p._midi(1,144,key,96);
    if(k===1) p._midi(1,176,71,dial);
    if(k===2) p._midi(1,176,74,46);
    if(k===18) send("native "+op);
    if(k===32 && op!=="m0") send("native swap");
    if(k===160 && op==="wire") p._detach();
    if(k===65) send("native hard");
    if(k===128 && op!=="m0") send("native swap");
    if(k===160 && op!=="wire") for(const key of [52,60,67,71]) p._midi(1,128,key,0);
    const ptr=p._render()>>1;
    const pcm = p.HEAP16.slice(ptr,ptr+128);
    blocks.push(Buffer.from(pcm.buffer));
    if(k===0) assert.deepEqual(state(),{active:1,error:0,pending:0});
    if(k===18) assert.equal(state().error,op==="m0"?2:0);
    if(k===32) {
      live=state().active;
      assert.equal(live,op==="m0"?1:op==="wire"?2:3);
      assert.match(cmd("edit on"),/^ERR/);
    }
    if(k===65) assert.deepEqual(state(),{active:live,error:3,pending:0});
    if(k===128) assert.equal(state().active,1);
  }
  const status=JSON.parse(cmd("status"));
  assert.equal(status.engine[3],0);
  assert.equal(blocks.slice(1,160).filter(b=>!b.some(Boolean)).length,0);
  assert.ok(!blocks[255].some(Boolean));
  send("native off"); p._render();
  assert.equal(state().active,0);
  send("native on"); p._render();
  send("show 2");
  assert.equal(state().active,0);
  return Buffer.concat(blocks);
}
const dry=play("m0"), wire=play("wire"), mist=play("mist");
assert.ok(wire.equals(mist) && dry.equals(play("mist",0)));
assert.ok(dry.subarray(0,32*256).equals(wire.subarray(0,32*256)));
assert.ok(!dry.subarray(32*256,128*256).equals(wire.subarray(32*256,128*256)));
assert.ok(dry.subarray(128*256).equals(wire.subarray(128*256)));
console.log("Studio · four 16,384-frame stereo runs. Both guests matched, M0 and hard-float refused. Held chord, CC71/74, detach, rollback, release and recall passed.");
