// Local, one-shot browser previews. Embedded for the standalone and gallery pages.
const ProbeSound = (() => {
  'use strict';
  const rate = 48000;
  const note = (key, at=0, length=.36, level=1) => ({key, at, length, level});
  const degree = i => 50 + [0, 2, 4, 7, 9][i % 5] + 12 * Math.floor(i / 5);

  // A soft pluck with a short attack, two fading overtones and a finite tail.
  // Render the whole phrase to one buffer so mute can also cancel future notes.
  function phrase(notes) {
    const end = Math.max(0, ...notes.map(n => n.at + n.length));
    const pcm = new Float32Array(Math.ceil(Math.min(end, 3) * rate));
    for (const {key, at, length, level} of notes) {
      const first = Math.round(at * rate);
      const count = Math.min(Math.round(length * rate), pcm.length - first);
      const step = 2 * Math.PI * 440 * 2 ** ((key - 69) / 12) / rate;
      for (let i=0; i<count; i++) {
        const a = i * step, envelope = Math.exp(-4 * i / count);
        const edge = Math.min(1, i / 200, (count - i - 1) / 480);
        const tone = Math.sin(a) + envelope * (.26 * Math.sin(2*a) + .11 * Math.sin(3*a));
        pcm[first+i] += level * .46 * edge * envelope * tone;
      }
    }
    return pcm;
  }

  function mount(root, score) {
    const toggle = root.querySelector('header .sound-toggle');
    const style = document.createElement('style');
    style.textContent = `
      header button.sound-toggle {
        display:inline-flex; align-items:center; justify-content:center; gap:7px; flex:none;
        min-width:138px; min-height:38px; padding:8px 11px; border:1px solid #76999c;
        border-radius:8px; background:#1b3940; color:#f6fffe;
        font:600 13px/1.2 system-ui,sans-serif; white-space:nowrap; cursor:pointer;
      }
      header button.sound-toggle:hover {background:#31565b}
      header button.sound-toggle[aria-pressed=true] {background:#89ebcd; color:#0d3430; border-color:#89ebcd}
      header button.sound-toggle[aria-pressed=true]:hover {background:#adf7de}
      header button.sound-toggle:focus-visible, header a.brand:focus-visible {
        outline:3px solid #51c7ed; outline-offset:3px; border-radius:6px;
      }
      header .sound-toggle svg {width:17px;height:17px;flex:none;fill:none;stroke:currentColor;stroke-width:1.9;stroke-linecap:round;stroke-linejoin:round}
      .sound-issue:empty {display:none}
      .sound-issue:not(:empty) {display:block;position:fixed;z-index:10;top:76px;right:4%;padding:12px;background:#ffe5cf;color:#472705;border-radius:6px;font:14px/1.4 system-ui,sans-serif}
      @media(max-width:480px) {header button.sound-toggle {min-width:122px;font-size:12px;padding:8px;gap:5px}}
      @media print {header button.sound-toggle {display:none}}
    `;
    (root.head || root).append(style);
    const issue = document.createElement('span');
    issue.className = 'sound-issue';
    issue.setAttribute('role','status');
    toggle.after(issue);
    // A saved preference can arm the next preview without opening an audio device.
    const key = 'minimidi.sound';
    let enabled = false, localOnly = false;
    let ctx, bus, source;
    function label(on) {
      toggle.setAttribute('aria-pressed',String(on));
      toggle.title = on ? 'Mute previews across miniMIDI labs' : 'Enable previews across miniMIDI labs';
      const path = on ? 'M15 8q4 4 0 8M18 5q7 7 0 14' : 'M16 9l6 6m-6 0 6-6';
      toggle.innerHTML = '<svg aria-hidden="true" viewBox="0 0 24 24"><path d="M2 9h4l6-5v16l-6-5H2z'+path+'"/></svg>' +
        (on ? 'Mute sound' : 'Enable sound');
    }
    function stop() {
      if (!source) return;
      source.onended = null;
      source.disconnect();
      source.stop();
      source = null;
    }
    function release() {
      if (!ctx) return;
      const old = ctx;
      ctx = null;
      old.onstatechange = null;
      bus.gain.value = 0;
      bus.disconnect();
      stop();
      bus = null;
      if (old.state !== 'closed') old.close().catch(()=>{});
    }
    function apply(on) {
      enabled = on;
      if (!on) release();
      label(on);
      issue.textContent = '';
    }
    function restore() {
      // A refused write leaves the last explicit choice in force for this page.
      if (localOnly) return;
      let value;
      try { value = localStorage.getItem(key); } catch { return; }
      apply(value === 'on');
    }
    function fail() {
      apply(false);
      issue.textContent = 'Preview unavailable. Check this tab’s audio permissions and try again.';
    }
    function openAudio() {
      const context = new (window.AudioContext || window.webkitAudioContext)();
      bus = context.createGain();
      bus.gain.value = .18;
      bus.connect(context.destination);
      ctx = context;
      context.onstatechange = () => {
        if (context === ctx && ['closed','interrupted'].includes(context.state)) release();
      };
    }
    function play(render=score) {
      if (!enabled || document.hidden) return;
      try {
        if (!ctx) openAudio();
        const active = ctx;
        if (active.state === 'suspended')
          active.resume().catch(()=>{ if (active === ctx) fail(); });
        stop();
        const item = render();
        const pcm = item instanceof Float32Array ? item : phrase(item);
        if (!pcm.length || !pcm.some(v=>v!==0)) return;
        const buffer = ctx.createBuffer(1, pcm.length, rate);
        buffer.copyToChannel(pcm,0);
        const voice = ctx.createBufferSource();
        voice.buffer = buffer;
        voice.connect(bus);
        voice.onended = () => {
          voice.disconnect();
          if (voice === source) source = null;
        };
        voice.start();
        source = voice;
      } catch { fail(); }
    }
    label(false);
    restore();
    toggle.onclick = () => {
      apply(!enabled);
      try {
        localStorage.setItem(key, enabled ? 'on' : 'off');
        localOnly = false;
      } catch { localOnly = true; }
      if (enabled) play();
    };
    window.addEventListener('storage', event => {
      if (event.key !== key && event.key !== null) return;
      try { if (event.storageArea && event.storageArea !== localStorage) return; }
      catch { return; }
      localOnly = false;
      apply(event.key === key && event.newValue === 'on');
    });
    window.addEventListener('pageshow',restore);
    document.addEventListener('visibilitychange',()=>{ if (document.hidden) release(); });
    window.addEventListener('pagehide',release);
    window.addEventListener('hashchange',stop);
    return {play, stop, get enabled() { return enabled; }};
  }
  return {mount, note, degree};
})();
