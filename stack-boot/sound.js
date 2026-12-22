// One short preview at a time. Share only the sound preference across labs.
(() => {
  const rate = 48000;
  const byId = id => document.getElementById(id);
  const toggle = byId('sound');
  const status = byId('soundStatus');
  const buttons = document.querySelectorAll('[data-preview]');
  const key = 'minimidi.sound';
  let enabled = false, context, source, ticket = 0;
  const cache = new Map();

  function stop() {
    ++ticket;
    if (source) {
      source.disconnect();
      source.stop();
      source = null;
    }
  }
  function silence() {
    stop();
    if (context) context.close();
    context = null;
    status.textContent = '';
  }
  function apply(on) {
    if (!on) silence();
    enabled = on;
    toggle.textContent = on ? 'Mute sound' : 'Enable sound';
    toggle.setAttribute('aria-pressed', String(on));
    buttons.forEach(b => b.disabled = !on);
  }
  function restore() {
    let value;
    try { value = localStorage.getItem(key); }
    catch { return apply(enabled); }
    apply(value === 'on');
  }
  toggle.onclick = () => {
    apply(!enabled);
    status.textContent = enabled ? 'Sound enabled. Choose a preview.' : 'Sound muted.';
    try { localStorage.setItem(key, enabled ? 'on' : 'off'); }
    catch { status.textContent += ' Preference applies to this page only.'; }
  };
  window.addEventListener('storage', event => {
    if (event.key === key || event.key === null) restore();
  });
  window.addEventListener('pageshow', restore);
  window.addEventListener('pagehide', silence);
  document.addEventListener('visibilitychange', () => { if (document.hidden) silence(); });
  restore();
  function cancelPreview() {
    if (context) { stop(); status.textContent = 'Choose a preview.'; }
  }
  document.addEventListener('input', cancelPreview);
  document.addEventListener('click', e => {
    if (e.target.closest('[data-board],#boards button')) cancelPreview();
  });

  async function pcm(name) {
    if (!cache.has(name)) {
      const res = await fetch(name+'.pcm');
      if (!res.ok) throw Error('PCM unavailable');
      const data = new Int16Array(await res.arrayBuffer());
      if (data.length !== (name==='sampler'?65536:240000)) throw Error('Incomplete render');
      cache.set(name, Float32Array.from(data, x => x/32768));
    }
    return cache.get(name);
  }
  function tones(hz) {
    const stride = 24000;
    return Float32Array.from({length:hz.length*stride}, (_,i) => {
      const t = i%stride/rate;
      const phase = 2*Math.PI*hz[Math.floor(i/stride)]*t;
      return Math.min(1,t*120,(.5-t)*60)*Math.exp(-4*t)*
        (.7*Math.sin(phase)+.22*Math.sin(2*phase)+.08*Math.sin(3*phase));
    });
  }
  function echo(dry) {
    // R23 lost pending repeats from slot 1400 through 2006.
    return dry.map((x,i) => {
      if (i<375*32 || (i>=1400*32 && i<2007*32)) return x;
      const delayed = Math.trunc(dry[i-375*32]*32768*9/16);
      return Math.max(-32768, Math.min(32767,x*32768+delayed))/32768;
    });
  }
  function reverb(dry, side, long, swap) {
    // Simulated stereo return with a 192-frame round trip and decaying taps.
    const out = new Float32Array(dry.length+(long?2:1)*rate);
    out.set(dry);
    const delays = side ? [1559,1789,1987,2111] : [1499,1747,1877,2081];
    for (const delay of delays) {
      const ring = new Float32Array(delay);
      for (let i=192;i<out.length;i++) {
        const k = i%delay;
        const blend = swap ? Math.min(1,i/rate/2) : 1;
        ring[k] = (dry[i-192]||0) + ring[k]*(.52+(long ? .33*blend : 0));
        out[i] += .15*ring[k];
      }
    }
    return out;
  }
  async function render(kind) {
    if (kind==="quartet") return window.quartetAudio();
    if (kind==="reed137") return [window.pocketPreview()];
    if (kind.startsWith("gap-")) return window.gapPreview(kind);
    if (kind==="halo") return [window.haloPreview()];
    if (kind==='stage') kind = Number(byId('stage').value)>=8 ? 'mix' : 'original';
    if (kind==='mix') return [await pcm('sampler')];
    if (kind==='edit') return [tones([64,72,60].map(n=>440*2**((n-69)/12)))];
    if (kind==='original') return [tones([130.8])];
    if (kind==='voice') {
      const pitch = parseFloat(byId('pitch').textContent);
      if (!Number.isFinite(pitch)) throw Error('No recorded pitch');
      return [tones([pitch])];
    }
    const dry = await pcm('switchback');
    if (kind==='recovery') return [echo(dry)];
    if (kind==='dry' || byId('save').disabled) return [dry];
    return [0,1].map(side=>reverb(dry,side,byId('tail').value==='1',byId('swap').value==='1'));
  }
  buttons.forEach(button => button.onclick = async () => {
    if (!enabled) return;
    stop();
    const id = ticket;
    try {
      // Start Web Audio only inside a play gesture, including after navigation.
      context ??= new AudioContext();
      await context.resume();
      if (ticket!==id) return;
      const channels = await render(button.dataset.preview);
      if (ticket!==id) return;
      const buffer = context.createBuffer(channels.length, channels[0].length, rate);
      let peak = 0;
      for (const channel of channels) for (const x of channel) peak=Math.max(peak,Math.abs(x));
      const level = .15/Math.max(.15,peak);
      channels.forEach((channel,c) => {
        const dest = buffer.getChannelData(c);
        for (let i=0;i<dest.length;i++)
          dest[i] = channel[i]*level*Math.min(1,i/144,(dest.length-1-i)/240);
      });
      source = context.createBufferSource();
      source.buffer = buffer;
      source.connect(context.destination);
      source.onended = () => {
        if (ticket!==id) return;
        source.disconnect();
        source = null;
        status.textContent = 'Preview finished.';
      };
      source.start();
      status.textContent = 'Playing · '+button.textContent.replace(/^Play /,'');
    } catch {
      if (ticket===id) { stop(); status.textContent = 'Preview unavailable. Try again after the page loads.'; }
    }
  });
})();
