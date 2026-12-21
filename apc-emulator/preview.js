// Browser host only. The downloadable controller remains a MIDI device.
(() => {
  "use strict";
  const rate = 48000;
  const style = document.createElement("style");
  style.textContent = `
    header { flex-wrap:wrap }
    header #sound {
      display:inline-flex; align-items:center; justify-content:center; gap:8px;
      min-height:38px; min-width:138px; padding:8px 12px; border-radius:7px;
      font:650 13px/1.35 system-ui,sans-serif; white-space:nowrap; cursor:pointer;
      background:#006451; color:white; border:1px solid #006451;
    }
    header #sound:hover { background:#004b3d }
    header #sound[aria-pressed=true] { border-color:#6aa693; background:#e2f5ee; color:#064e40 }
    header #sound:before { content:""; width:9px; height:9px; border-radius:50%;
      box-sizing:border-box; border:1.5px solid currentColor; margin:0; background:transparent }
    header #sound[aria-pressed=true]:before { background:currentColor; margin:0 }
    header #sound:disabled { opacity:.58; cursor:wait }
    header #sound:focus-visible, header .brand:focus-visible { outline:3px solid #007abb; outline-offset:3px }
    header .sound-error { color:#912d16; font:600 13px/1.4 system-ui,sans-serif }
  `;
  document.head.append(style);
  const home = document.querySelector("header .brand");
  // A downloaded file has no site root. Preserve any gallery-relative URL.
  if (location.protocol === "file:" && home?.getAttribute("href") === "/minimidi")
    home.href = "https://ai.dweomyr.it/minimidi";

  window.ApcPreview = function (level = 0.65) {
    const button = document.querySelector("header #sound");
    const error = document.createElement("span");
    error.className = "sound-error";
    error.setAttribute("role", "status");
    error.hidden = true;
    button.after(error);
    const soundKey = "minimidi.sound";
    let enabled = false,
      pageOnly = false,
      context,
      output,
      next = 0,
      pending = false,
      panic = false;
    const sources = new Set(),
      resets = [];
    function active() {
      // Queue the very first key or replay even if resume() is still settling.
      return !!context && (pending || context.state === "running") && !panic;
    }
    function clear() {
      next = 0;
      for (const source of sources) {
        source.disconnect();
        source.stop();
      }
      sources.clear();
      for (const reset of resets) reset();
    }
    function stopOutput() {
      const previous = context;
      context = undefined;
      pending = false;
      if (output) {
        output.gain.value = 0;
        output.disconnect();
        output = undefined;
      }
      clear();
      if (previous && previous.state !== "closed") previous.close().catch(() => {});
    }
    // The preference survives navigation. The audio graph needs a fresh gesture.
    function setPreference(on, reason = "") {
      enabled = on;
      if (!on) stopOutput();
      button.textContent = on ? "Mute sound" : "Enable sound";
      button.setAttribute("aria-pressed", String(on));
      error.hidden = !reason;
      error.textContent = reason;
    }
    function restorePreference() {
      if (pageOnly) return;
      let value;
      try {
        value = localStorage.getItem(soundKey);
      } catch {
        return; // If storage is inaccessible, keep the page's choice (initially off).
      }
      setPreference(value === "on");
    }
    async function openAudio() {
      if (!enabled || document.hidden || (context && context.state !== "suspended")) return;
      let opened = context;
      try {
        if (!opened) {
          const Audio = window.AudioContext || window.webkitAudioContext;
          opened = context = new Audio({ latencyHint: "interactive" });
          output = opened.createGain();
          output.gain.value = 0;
          output.connect(opened.destination);
        }
        pending = true;
        await opened.resume();
        if (context !== opened) return;
        pending = false;
        output.gain.value = panic ? 0 : level;
      } catch {
        if (opened === context) setPreference(false, "Audio unavailable. Check your browser and try again.");
      }
    }
    restorePreference();
    button.disabled = false;
    button.addEventListener("mousedown", (e) => e.preventDefault());
    button.onclick = () => {
      setPreference(!enabled);
      try {
        localStorage.setItem(soundKey, enabled ? "on" : "off");
        pageOnly = false;
      } catch {
        pageOnly = true; // Keep this choice over pageshow even if only writes are blocked.
      }
      if (enabled) openAudio();
    };
    // Capture before the controller emits MIDI or a transport starts a render.
    function gesture(event) {
      if (!enabled || !event.isTrusted || event.target.closest?.("a, #sound")) return;
      if (event.key === "Tab" || event.ctrlKey || event.metaKey || event.altKey) return;
      openAudio();
    }
    for (const type of ["pointerdown", "pointerup", "keydown", "click"])
      window.addEventListener(type, gesture, true);
    window.addEventListener("storage", (event) => {
      if (event.key !== soundKey && event.key !== null) return;
      try {
        if (event.storageArea && event.storageArea !== localStorage) return;
      } catch {
        return;
      }
      pageOnly = false;
      setPreference(event.key === soundKey && event.newValue === "on");
    });
    window.addEventListener("pageshow", restorePreference);
    window.addEventListener("pagehide", stopOutput);
    document.addEventListener("visibilitychange", () => {
      if (document.hidden) stopOutput();
    });

    function queue(source, at, destination = output) {
      source.connect(destination);
      sources.add(source);
      source.onended = () => {
        sources.delete(source);
        source.disconnect();
      };
      source.start(at);
    }
    // Interleaved stereo PCM16 (Night 8 and Reed) or planar float (stock engine).
    function play(data, taper = false) {
      if (!active()) return;
      const planar = Array.isArray(data);
      const n = planar ? data[0].length : data.length / 2;
      const audio = context.createBuffer(2, n, rate);
      for (let c = 0; c < 2; ++c) {
        if (planar) audio.copyToChannel(data[c], c);
        else {
          const samples = audio.getChannelData(c);
          for (let i = 0; i < n; ++i) samples[i] = data[i * 2 + c] / 32768;
        }
        if (taper) {
          const samples = audio.getChannelData(c);
          for (let i = 0; i < Math.min(n / 2, 120); i++) {
            samples[i] *= i / 120;
            samples[n - i - 1] *= i / 120;
          }
        }
      }
      const src = context.createBufferSource();
      src.buffer = audio;
      next = Math.max(next, context.currentTime + 0.005);
      queue(src, next);
      next += audio.duration;
    }
    // Advance the same renderer while muted. Never start a second music clock.
    function stream(render, size = 8) {
      let wall = performance.now(),
        position = -1,
        advanced = wall;
      return () => {
        const now = performance.now();
        if (document.hidden) {
          wall = now;
          return;
        }
        if (active() && !pending) {
          if (context.currentTime !== position) {
            position = context.currentTime;
            advanced = now;
          }
          if (now - advanced > 500) setPreference(false, "Audio clock stalled. Enable sound to retry.");
        }
        if (active()) {
          const deadline = context.currentTime + 0.032;
          while (next < deadline && active()) play(render(size));
          wall = now;
        } else {
          wall = Math.max(wall, now - 100);
          let blocks = Math.floor(((now - wall) * rate) / 64000);
          while (blocks > 0) {
            const n = Math.min(32, blocks);
            render(n);
            blocks -= n;
            wall += (n * 64000) / rate;
          }
        }
      };
    }

    // Only the monitor, pair and R85 lack a renderer. Give each keyboard
    // independent sustain and voices. Never infer music from LED feedback.
    function instrument(bright = false) {
      const voices = new Map();
      let pedal = false,
        wave;
      resets.push(() => {
        voices.clear();
        pedal = false;
        wave = undefined;
      });
      function finish(id) {
        const voice = voices.get(id);
        if (!voice) return;
        const t = Math.max(context.currentTime, voice.start + 0.045);
        voice.amp.gain.setTargetAtTime(0, t, 0.036);
        voice.source.stop(t + 0.22);
        voices.delete(id);
      }
      function note(id, pitch, velocity, percussive = false) {
        if (!active()) return;
        if (!velocity) {
          if (pedal && voices.has(id)) voices.get(id).latched = true;
          else finish(id);
          return;
        }
        finish(id);
        if (voices.size >= 16) finish(voices.keys().next().value);
        const source = context.createOscillator(),
          amp = context.createGain();
        if (!wave)
          wave = context.createPeriodicWave(
            [0, 0, 0, 0, 0, 0],
            bright ? [0, 1, 0.46, 0.24, 0.14, 0.08] : [0, 1, 0.22, 0.11, 0.04, 0.02],
          );
        source.setPeriodicWave(wave);
        source.frequency.value = 440 * 2 ** ((pitch - 69) / 12);
        const start = context.currentTime,
          peak = (0.105 * velocity) / 127;
        amp.gain.setValueAtTime(0, start);
        amp.gain.linearRampToValueAtTime(peak, start + 0.006);
        amp.gain.setTargetAtTime(percussive ? 0 : peak * 0.35, start + 0.007, percussive ? 0.06 : 0.38);
        amp.connect(output);
        queue(source, start, amp);
        if (percussive) source.stop(start + 0.4);
        else voices.set(id, { source, amp, start });
      }
      function sustain(down) {
        if (!active()) return;
        pedal = down;
        if (!down) for (const [id, v] of voices) if (v.latched) finish(id);
      }
      function midi({ cable, bytes: [s, n, v] }) {
        if (s === 176 && !cable && n === 64) return sustain(v >= 64);
        if (s !== 144 && s !== 128) return;
        if (!cable) note(n, n, s === 144 ? v : 0);
        else if (n < 40 && s === 144 && v)
          note(null, 36 + 12 * Math.floor(n / 5) + [0, 2, 4, 7, 9][n % 5], v, true);
        else if (n === 81 && s === 144 && v) for (const id of voices.keys()) finish(id);
      }
      return { note, sustain, midi };
    }
    return {
      active,
      play,
      stream,
      clear,
      instrument,
      panic(on) {
        if (panic === !!on) return;
        panic = !!on;
        if (output) output.gain.value = panic || pending ? 0 : level;
        if (panic) clear();
      },
    };
  };
})();
