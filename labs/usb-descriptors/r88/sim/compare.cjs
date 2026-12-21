const assert = require("node:assert/strict");
const fs = require("node:fs");
const b = __dirname + "/../../build/r88/";
const m = require(b + "wasm/model.js")();
const say = line=>m.ccall("control88","string",["string"],[line+"\n"]);
assert.equal(say("profile"),"R88 studio");
assert.equal(say("profile solo"),"OK");
assert.equal(m._mode88(),1);
assert.equal(say("return 6*7"),"42");
assert.match(say("mm.level(10); while true do end"),/^ERR/);
assert.equal(say("return mm.level()"),"96");
const out = Buffer.alloc(96000);
for (let i=0;i<1000;i++) {
  if(i===32)for(const k of [60,64,67,71])assert(m._midi88(9,144,k,98));
  if(i===160)assert(m._midi88(11,176,64,127));
  if(i===240)for(const k of [60,64,67,71])assert(m._midi88(8,128,k,0));
  if(i===300)m._detach88(0);
  if(i===360)assert(m._midi88(11,176,7,82));
  if(i===400)assert(m._midi88(11,176,64,0));
  if(i===650)assert.equal(say("mm.note(72,110)"),"OK");
  if(i===740)assert.equal(say("mm.note(72,0)"),"OK");
  const p=m._frame88();
  out.set(m.HEAPU8.subarray(p,p+96),i*96);
}
assert(out.equals(fs.readFileSync(b+"test.s16")));
assert.equal(say("return mm.status()"),"solo level=82 rev=1 voices=0 frames=48000 midi=11");
assert.equal(say("profile studio"),"OK");
assert.equal(m._mode88(),0);
console.log("WASM = native across 48,000 mono frames, returned to Studio.");
