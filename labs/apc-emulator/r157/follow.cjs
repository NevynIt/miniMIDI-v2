const assert = require("node:assert/strict");
const fs = require("node:fs");
const root = new URL("../web/", "file://" + __filename);

async function engine(name) {
  if (name.endsWith(".html")) {
    const html = fs.readFileSync(new URL(name,root), "utf8");
    const bytes = Buffer.from(html.match(/WASM="([A-Za-z0-9+/=]+)"/)[1], "base64");
    const { instance: {exports: p} } = await WebAssembly.instantiate(bytes);
    p._initialize();
    return {
      input: (s,n,v)=>p.sendEvent(1<<24 | s<<16 | n<<8 | v),
      render: ()=>p.render(),
      lamp: i=>new Uint8Array(p.memory.buffer,p.lights()+3*i,3)[2],
    };
  }
  const m = await require(new URL(name,root).pathname)();
  m._init();
  return {
    input: (s,n,v)=>m._input(1,s,n,v),
    render: ()=>m._render(name.startsWith("r135") ? 192 : 3),
    lamp: i=>(m._led ? m._led(i) : m._lamp(i)) & 255,
    state: m._led ? i=>m._state(i,0) : undefined,
  };
}

(async()=>{
  for (const name of ["live/core.js","r101/alpha.js","r135/library.js","pocket/index.html","p85-wrap/index.html"]) {
    const p = await engine(name);
    const tap = n=>{ p.input(144,n,127); p.input(128,n,0); };
    const beat = ()=>Array.from({length:8},(_,i)=>p.lamp(i+32)).indexOf(3);
    tap(98); tap(36); // Steps
    tap(5); p.render();
    assert.equal(beat(),5,name+" manual");
    tap(91);
    const seen=[];
    for (let block=0;block<1300;block++) {
      p.render();
      const b=beat();
      if (seen.at(-1)===b) continue;
      assert.equal(p.lamp(2),3,name+" first row active on beat "+b);
      if (p.state) assert.equal(p.state(6),b);
      seen.push(b);
      if (seen.length===9) break;
    }
    assert.deepEqual(seen,[0,1,2,3,4,5,6,7,0],name);
    tap(81); tap(3); p.render(); assert.equal(beat(),3);
    console.log(name, "beats",seen.map(b=>b+1).join(" "), "wrap and stopped browsing ok");
  }
  require("../web/surfaces/pages.js");
  const lanes=ApcPages.lanes();
  const tracks=Array.from({length:8},(_,i)=>({name:"T"+(i+1),slots:[],steps:[],takes:[]}));
  const state={playing:true,tracks,strips:tracks};
  for (const step of [7,8,15,0,11,3]) {
    state.step=step;
    for(const lane of tracks)lane.step=step;
    const frame=lanes.draw({state});
    assert.equal(frame.sub,step<8?"1–8":"9–16");
    assert.equal(frame.pads[step%8].color,3);
  }
  state.playing=false;
  lanes.draw({state}).pads[35].press();
  assert.equal(lanes.draw({state}).sub,"9–16");
  console.log("Lanes 8-step banks, wrap, jump and stopped browsing ok");
})().catch(err=>{console.error(err.stack.slice(0,600));process.exitCode=1;});
