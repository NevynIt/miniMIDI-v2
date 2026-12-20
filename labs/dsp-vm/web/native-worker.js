// The same Studio worker used by the six-cover tests, on its own virtual Pico.
importScripts("r17.js");
const pico = StudioModule();
pico._storage();
if (!pico._start()) throw Error("Studio startup failed");
const cmd = s => pico.ccall("command", "string", ["string", "number"], [s, 0]);
function send(s) {
  const reply = cmd(s);
  if (reply !== "OK") throw Error(reply);
}
for (const s of ["show 1", "quiet", "wire 0 1", "audio 2 3", "master 100", "quiet", "native on"]) send(s);
const chords = [[48,55,64,71],[50,57,65,72],[53,60,64,69],[57,64,67,72]];
let held = [], history = 0, frames = 0;
function play(index) {
  for (const n of held) pico._midi(1,128,n,0);
  held = chords[index];
  for (const n of held) pico._midi(1,144,n,96);
}
function chunk(message) {
  const {action, chord, cc, value, ticket} = message;
  if (action) send("native "+action);
  if (chord !== undefined) play(chord);
  if (cc !== undefined) pico._midi(1,176,cc,value);
  const buffer = new Int16Array(1536);
  for (let i=0; i<buffer.length; i+=64) {
    const ptr = pico._render()>>1;
    for (let j=0; j<64; j++) buffer[i+j] = pico.HEAP16[ptr+2*j];
  }
  const state = JSON.parse(cmd("native status"));
  if (state.pending) throw Error("Studio did not consume the request");
  if (action && !state.error) {
    if (action==="wire" || action==="mist") history = action==="mist"?3:2;
  }
  frames += buffer.length;
  postMessage({pcm:buffer, ...state, pull:!!message.pull, standby:state.active===1?history:1, action, frames, ticket}, [buffer.buffer]);
}
onmessage = e => chunk(e.data);
chunk({chord:0});
