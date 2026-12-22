// One output switch per document, deliberately never saved with a user's draft.
// The nested Solo keyboard feeds the parent's actual WASM samples to this bus.
(() => {
  if (window.frameElement?.soloModel) {
    window.mmSound = parent.mmSound;
    window.mmSound.listen(document);
    return;
  }
  const header = document.querySelector("header");
  // Portable copies and their blob companions have no HTTP root.
  const logo = header.querySelector('a[href="/minimidi"]');
  if (logo && (location.protocol === "file:" || location.protocol === "blob:")) {
    logo.href = new URL(
      "/minimidi",
      location.origin.startsWith("http") ? location.origin : "https://ai.dweomyr.it",
    );
    logo.target = "_top";
  }
  const host = header.querySelector(".mast, .top") || header;
  const css = document.createElement("style");
  css.textContent = `
    header .mm-audition { display:flex; flex-wrap:wrap; align-items:center; gap:6px; justify-content:flex-end; }
    header .mm-audition button, #deck .mm-audition button {
      font:650 14px/1.2 system-ui,sans-serif; min-height:40px; padding:9px 13px;
      border-radius:11px; border:1px solid #aac2b8; color:#103432; background:#fff;
      display:inline-flex; align-items:center; justify-content:center; gap:7px; cursor:pointer;
      white-space:nowrap; letter-spacing:0; text-transform:none; margin:0;
    }
    header .mm-audition button:hover { border-color:#146b61; background:#eefae8; }
    header .mm-audition #mm-sound, #deck .mm-audition #mm-sound {color:white; background:#123534; border-color:#123534;}
    header .mm-audition #mm-sound[aria-pressed=true], #deck .mm-audition #mm-sound[aria-pressed=true] {
      color:#123534; background:#cafa7a; border-color:#94be51;
    }
    header .mm-audition button:disabled, #deck .mm-audition button:disabled {
      cursor:default; background:#f4f6f3; color:#526561; border-color:#d6e0d9; opacity:1;
    }
    header .mm-audition svg {width:17px;height:17px;flex-shrink:0;display:block;}
    header .mm-audition [aria-pressed=false] .waves,header .mm-audition [aria-pressed=true] .slash {display:none;}
    header .mm-audition [hidden] {display:none!important}
    header .mm-sr {position:absolute;width:1px;height:1px;overflow:hidden;clip-path:inset(50%);white-space:nowrap}
    header .mm-brand {display:inline-flex;align-items:center;color:inherit;text-decoration:none;letter-spacing:-.04em;
      min-height:38px;white-space:nowrap;font:bold 21px/1.1 system-ui,sans-serif;}
    header .mm-audition button:focus-visible, header a:focus-visible {outline:3px solid #2079cf;outline-offset:3px;}
    header .mm-sound-error {font:14px/1.4 system-ui; color:#b32a14; padding:7px 0;}
    @media(max-width:520px){header .mm-audition button,#deck .mm-audition button {padding:8px 10px;font-size:13px}}
  `;
  document.head.append(css);
  const controls = document.createElement("div");
  controls.className = "mm-audition";
  controls.translate = false;
  controls.lang = "en";
  controls.innerHTML = `
    <button id="mm-sound" type="button" aria-pressed="false" aria-describedby="mm-description">
      <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">
        <path d="M3 9h4l5-5v16l-5-5H3z"/><path class="slash" d="m16 9 6 6m0-6-6 6"/>
        <path class="waves" d="M16 8q4 4 0 8m3-11q7 7 0 14"/>
      </svg><span>Enable sound</span>
    </button>
    <button id="mm-preview" type="button" hidden disabled aria-describedby="mm-description"></button>
    <span id="mm-description" class="mm-sr">Enable sound to hear the next performance.</span>
    <span class="mm-sound-error" role="status" hidden></span>`;
  host.append(controls);
  const toggle = controls.querySelector("#mm-sound");
  const preview = controls.querySelector("#mm-preview");
  const description = controls.querySelector("#mm-description");
  const error = controls.querySelector('[role="status"]');
  const media = [...document.querySelectorAll("audio, video")];
  const gates = new Map(),
    sources = new Set(),
    cache = new Map();
  const preference = "minimidi.sound";
  let active = false,
    audible = false,
    unsaved = false,
    ctx,
    next = 0,
    epoch = 0,
    ready = () => true;

  // Gate only the final output. Upstream DSP, meters and editors continue working.
  function output(context) {
    if (!gates.has(context)) {
      const gain = context.createGain();
      gain.gain.value = audible ? 1 : 0;
      gain.connect(context.destination);
      gates.set(context, gain);
      context.addEventListener("statechange", () => {
        if (context.state === "closed") gates.delete(context);
      });
    }
    return gates.get(context);
  }
  function stop() {
    ++epoch;
    next = 0;
    for (const node of sources) {
      node.disconnect();
      node.stop();
    }
    sources.clear();
  }
  function route(on) {
    audible = on;
    for (const [context, gate] of gates) {
      if (context.state === "closed") {
        gates.delete(context);
        continue;
      }
      gate.gain.value = on ? 1 : 0;
      if (on && context.state === "suspended") context.resume().catch(fail);
    }
    for (const player of media) {
      player.muted = !on;
      if (!on && !player.paused) player.pause();
    }
    if (!on) stop();
  }

  // Restoring an enabled preference arms the next gesture. Never resume a
  // running simulator, media element or queued preview in response to storage.
  function set(on, explicit = false) {
    const changed = active !== on;
    active = on;
    if (!on || explicit) route(on);
    toggle.setAttribute("aria-pressed", String(on));
    toggle.querySelector("span").textContent = on ? "Mute sound" : "Enable sound";
    preview.disabled = !on || !ready();
    error.hidden = true;
    if (changed) document.dispatchEvent(new CustomEvent("mm-sound-change", { detail: on }));
  }
  function fail(e) {
    if (!audible) return;
    error.textContent = "Could not play preview. " + e.message;
    error.hidden = false;
  }
  function listen(doc) {
    const unlock = (event) => {
      if (!active || audible || !event.isTrusted || event.target.closest?.("#mm-sound")) return;
      route(true);
    };
    for (const type of ["pointerdown", "keydown", "click"]) doc.addEventListener(type, unlock, true);
  }
  function restore() {
    // When writes alone are blocked, a stale read must not undo a local mute.
    let on = active;
    try {
      if (!unsaved) on = localStorage.getItem(preference) === "on";
    } catch {
      // Storage may be inaccessible in a private tab or a downloaded file.
    }
    set(on);
  }
  toggle.onclick = () => {
    set(!active, true);
    try {
      localStorage.setItem(preference, active ? "on" : "off");
      unsaved = false;
    } catch {
      unsaved = true;
    }
  };
  window.addEventListener("storage", (event) => {
    if (event.key !== preference && event.key !== null) return;
    try {
      if (event.storageArea && event.storageArea !== localStorage) return;
    } catch {
      return;
    }
    unsaved = false;
    set(event.key === preference && event.newValue === "on");
  });
  listen(document);
  restore();
  window.addEventListener("pageshow", restore);
  window.addEventListener("pagehide", () => route(false));
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) route(false);
    else restore();
  });

  function configure(label, action, help, isReady = () => true) {
    ready = isReady;
    preview.disabled = !active || !ready();
    preview.hidden = !action;
    preview.textContent = label;
    preview.title = help;
    description.textContent = help;
    preview.onclick = () => {
      if (!audible) return;
      error.hidden = true;
      try {
        Promise.resolve(action()).catch(fail);
      } catch (e) {
        fail(e);
      }
    };
  }
  function context() {
    if (!ctx || ctx.state === "closed") ctx = new AudioContext({ latencyHint: "interactive" });
    if (ctx.state === "suspended") ctx.resume().catch(fail);
    return ctx;
  }
  function schedule(node, dest, at, duration, offset) {
    sources.add(node);
    node.addEventListener("ended", () => {
      sources.delete(node);
      node.disconnect();
    });
    node.connect(dest);
    if (offset === undefined) {
      node.start(at);
      node.stop(at + duration);
    } else node.start(at, offset, duration);
  }
  function fade(c, at, duration, volume) {
    const gain = c.createGain();
    const ramp = Math.min(0.01, duration / 4);
    gain.gain.setValueAtTime(0, at);
    gain.gain.linearRampToValueAtTime(volume, at + ramp);
    gain.gain.setValueAtTime(volume, at + duration - ramp);
    gain.gain.linearRampToValueAtTime(0, at + duration);
    gain.connect(output(c));
    return gain;
  }
  // An old decode must never start after a mute, a second click or a page switch.
  async function clip(
    url,
    { offset = 0, duration = Infinity, channel, volume = 0.42, started, fresh = false } = {},
  ) {
    if (!audible) return;
    stop();
    const token = epoch,
      c = context();
    try {
      let pending = cache.get(url);
      if (!pending || fresh) {
        pending = fetch(url)
          .then((r) => {
            if (!r.ok) throw Error("Missing audio");
            return r.arrayBuffer();
          })
          .then((data) => c.decodeAudioData(data));
        if (!fresh) cache.set(url, pending);
      }
      const decoded = await pending;
      if (!audible || token !== epoch) return;
      if (typeof offset === "function") offset = offset();
      duration = Math.min(duration, decoded.duration - offset);
      if (duration <= 0) return;
      const node = c.createBufferSource();
      if (channel === undefined) node.buffer = decoded;
      else {
        const one = c.createBuffer(1, decoded.length, decoded.sampleRate);
        one.copyToChannel(decoded.getChannelData(channel), 0);
        node.buffer = one;
      }
      const at = c.currentTime + 0.005;
      schedule(node, fade(c, at, duration, volume), at, duration, offset);
      started?.(c, at);
    } catch (e) {
      cache.delete(url);
      if (epoch === token) fail(e);
    }
  }
  function pcm(samples, stream = false, channels = 1) {
    if (!audible || !samples.length) return;
    if (!stream) stop();
    const c = context();
    const b = c.createBuffer(channels, samples.length / channels, 48000);
    for (let ch = 0; ch < channels; ch++) {
      const data = b.getChannelData(ch);
      for (let i = 0; i < data.length; ++i) data[i] = samples[channels * i + ch] / 32768;
    }
    const node = c.createBufferSource();
    node.buffer = b;
    if (next < c.currentTime || next > c.currentTime + 0.17) next = c.currentTime + 0.045;
    schedule(node, stream ? output(c) : fade(c, next, b.duration, 0.9), next, b.duration, 0);
    next += b.duration;
  }
  // A small score for views that expose MIDI or events, but no PCM.
  // Rows are MIDI note, seconds from start, length, gain, waveform and pan.
  function score(notes, replace = true) {
    if (!audible) return;
    if (replace) stop();
    const c = context(),
      base = c.currentTime + 0.01;
    for (const [key, t, length = 0.26, level = 0.095, type = "sine", pan = 0] of notes) {
      if (!level) continue;
      const osc = c.createOscillator(),
        env = c.createGain(),
        stereo = c.createStereoPanner();
      const at = base + t;
      osc.type = type;
      osc.frequency.value = 440 * 2 ** ((key - 69) / 12);
      env.gain.setValueAtTime(0, at);
      env.gain.linearRampToValueAtTime(level, at + 0.009);
      env.gain.exponentialRampToValueAtTime(0.0001, at + length);
      stereo.pan.value = pan;
      env.connect(stereo).connect(output(c));
      schedule(osc, env, at, length, undefined);
    }
  }
  window.mmSound = {
    get enabled() {
      return active;
    },
    output,
    listen,
    configure,
    stop,
    clip,
    score,
    pcm,
  };
})();
