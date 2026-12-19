// The standard check uses Sequencer's real text/JSON API. Passing a Rig web
// directory also exercises that checkout's worker with in-memory test ports.
const assert = require("node:assert/strict");
const { execFileSync } = require("node:child_process");
const path = require("node:path");
const { pathToFileURL } = require("node:url");
for (const name of ["bridge","controller","pages"]) require("../web/surfaces/" + name + ".js");
const { scoreView, scoreCommands, rigView, rigDispatch } = ApcBridge;
const eq = assert.deepEqual;
const history = [];
function run(...ops) {
  history.push(...ops.map(params => params.join(" ")));
  const out = execFileSync(path.resolve(__dirname,"../build/score-cli"),
    { input: history.join("\n")+"\n", encoding:"utf8" });
  const result = out.trim().split("\n").map(line => JSON.parse(line));
  for (const s of result) assert(s.result[0] <= 1, JSON.stringify(s.result));
  return result.at(-1);
}
let state = run(["put",0,0,136,499999,147,61,85,23,90,2,3]);
function execute(action) {
  const commands = scoreCommands(state,action);
  if (!commands) return false;
  state = run(...commands);
  return true;
}
const note = scoreView(state).tracks[0].steps[0];
assert(execute({type:"step",track:0,slot:0,step:0,...note,velocity:70}));
eq(state.rows[0],[1,0,0,136,499999,147,61,70,23,90,2,3,0]);
assert(!execute({type:"step",track:0,slot:0,step:0,id:0,pitch:-1}));
assert(execute({type:"mix",track:0,transpose:4,swing:25,mute:true}));
eq(state.mix[0],[4,100,25,0,0,1,0,0,1440000]);
assert(execute({type:"tempo",bpm:108}));
assert(execute({type:"transport",op:"record",track:1}));
state = run(["in",0,1,144,72,83,1],["advance",960],["in",0,1,128,72,0,1]);
assert(execute({type:"transport",op:"record",track:1}));
eq(scoreView(state).tracks[1].takes[0],1);
assert(execute({type:"transport",op:"undo",track:1}));
eq(scoreView(state).tracks[1].takes[0],0);
assert(execute({type:"launch",track:-1,slot:1}));
assert(scoreView(state).tracks.every(t => t.pending === 1));
state = run(["advance",110000]);
assert(scoreView(state).tracks.every(t => t.slot === 1));
assert(execute({type:"transport",op:"stop",track:0}));
assert(!execute({type:"step",track:0,slot:0,step:0,id:1,pitch:-1}));
console.log("Sequencer command bridge OK. Live take, undo, mix, bar launch, edit guards and row preservation.");

async function worker(dir) {
  const url = name => pathToFileURL(path.resolve(dir,name)).href;
  const model = await import(url("model.js"));
  global.self = {};
  const timer = global.setInterval;
  global.setInterval = () => {}; // No worker heartbeats in this synchronous test.
  try { await import(url("session.js")); } finally { global.setInterval = timer; }
  let rig;
  const trace = [];
  const port = { close() {}, postMessage(m) {
    if (m.type === "state") rig = structuredClone(m.rig);
    if (m.type === "trace") trace.push(m);
  }};
  self.onconnect({ ports:[port] });
  const emit = data => port.onmessage({data});
  emit({type:"join",page:"apc"});
  const read = () => rigView(rig,scoreView(state),model);
  const c = ApcSurface.create({pages:ApcPages.defaults, read,
    dispatch:a => rigDispatch(rig,a,emit,execute), feedback:() => {}});
  const tap = n => { c.input(1,[144,n,127]); c.input(1,[128,n,0]); };
  tap(33);
  assert(rig.players[1].sources & 1);
  c.input(0,[144,66,100]);
  c.input(0,[128,66,0]);
  eq(trace.map(m=>m.targets),[[0,1],[0,1]]);
  tap(37);
  assert(!rig.capture);
  tap(83);
  tap(24);
  eq(read().tracks[0].steps[0].pitch,36);
  tap(84);
  tap(64);
  assert(read().tracks.every(t => t.slot === 0));
  tap(85);
  tap(16);
  eq(rig.strips[0].level,50);
  tap(0);
  assert(rig.strips[0].mute);
  c.input(1,[176,55,1]);
  eq(rig.master,75);
  tap(86);
  tap(16);
  eq(rig.strips[0].routes,7);
  c.transport("panic");
  assert(rig.panic);
  c.transport("resume");
  assert(!rig.panic);
  c.dispose();
  emit({type:"bye"});
  console.log("Virtual Rig worker API OK. Two key destinations, capture, editor, mixer, sends, Panic and Resume.");
}
if (process.argv[2]) worker(process.argv[2]).catch(e => { console.error(e); process.exitCode = 1; });
