// Both NIGHT 8 pages play the same R46 samples. Keep frame zero for
// complete replays so that the initial rest survives.
const nightSamples = /*SAMPLES*/{};
function playNight(ctx, out, events, origin=0, voices=[], buffers=new Map()) {
  const sounds = nightSamples;
  for(const [frame,track,status,key,velocity,src,port] of events) {
    const id=[track,status&15,key,src,port].join('-');
    const t=origin + frame / 48000;
    if((status&240)===128 || ((status&240)===144&&!velocity)){
      const v=voices.find(x=>x.id===id&&!x.released);
      if(v){
        v.released=true;
        v.gain.gain.setTargetAtTime(0,t,.026);
        v.node.stop(t+.14);
      }
    } else if((status&240)===144){
      const name=track===2?key:track===1?'halo':'reed';
      if(!sounds[name]) continue;
      if(!buffers.has(name)){
        const pcm=new Int16Array(Uint8Array.from(atob(sounds[name]),c=>c.charCodeAt(0)).buffer);
        const b=ctx.createBuffer(1,pcm.length,22050);
        b.getChannelData(0).set(Float32Array.from(pcm,x=>x/32768));
        buffers.set(name,b);
      }
      const node=ctx.createBufferSource(), gain=ctx.createGain();
      node.buffer=buffers.get(name);
      if(track!==2) node.playbackRate.value=2**((key-(track===1?72:60))/12);
      gain.gain.value=.28*velocity/127;
      node.connect(gain).connect(out);
      const v={node,gain,id};
      node.onended=()=>{const i=voices.indexOf(v);if(i>=0) voices.splice(i,1);};
      voices.push(v);
      node.start(t);
    }
  }
}
