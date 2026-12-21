// The inspector keeps typed views into its WASM memory. Use the same compiled
// route in a second instance to hear the continuation without disturbing them.
let previewAPI;
function audition(start=state.first) {
  const count = Math.min(16384, duration-start);
  const channel = mode==='both' ? ['dry','wet'] : [mode];
  const gap = hzRate * .06;
  const pcm = new Float32Array(count * channel.length + gap * (channel.length-1));
  const read = (dry,wet,side) => side==='dry' ? dry : side==='wet' ? wet : (wet-dry)/2;
  const audible = channel.map(side=>data.p.some(p=>read(p.dry,p.wet,side)!==0));
  if (!audible.some(Boolean)) return pcm;
  function sample(i,dry,wet) {
    const fade = Math.min(1,i/96,(count-i-1)/288);
    for(let k=0;k<channel.length;k++)
      if(audible[k]) pcm[k*(count+gap)+i] = fade * read(dry,wet,channel[k])/32768;
  }
  let i=0;
  for (;i<count && start+i<state.first+state.n;i++) {
    const p = data.p[start+i-state.first];
    sample(i,p.dry,p.wet);
  }
  if (i===count) return pcm;
  if (!previewAPI) {
    previewAPI = new WebAssembly.Instance(wasm).exports;
    previewAPI._initialize();
  }
  const a=previewAPI;
  while (i<count) {
    const first = Math.min(start+i,duration-8192);
    if (!a.capture(first,8192,state.link,state.lane,state.port,state.gain,state.flood))
      throw Error('Cannot render preview');
    const words = new Int16Array(a.memory.buffer,a.points(),8192*6);
    for (;i<count && start+i<first+8192;i++) {
      const j = (start+i-first)*6;
      sample(i,words[j],words[j+1]);
    }
  }
  return pcm;
}
const preview = ProbeSound.mount(document,audition);
function listenAtCursor() {
  preview.play(()=>audition(Math.max(state.first,state.frame-96)));
}
