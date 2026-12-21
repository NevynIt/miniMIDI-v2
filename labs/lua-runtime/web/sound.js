// One output per document. Only the header may open it. Never replay a muted queue.
window.LabSound = (() => {
  // A downloaded page has no HTTP origin for its root-relative menu.
  const home = document.querySelector("header a.brand");
  if (location.protocol === "file:" && home.getAttribute("href") === "/minimidi")
    home.href = "https://ai.dweomyr.it/minimidi";
  const button = document.getElementById("listen");
  const error = document.getElementById("soundError");
  const sources = new Set();
  let context, master, next = 0, session = 0;
  const enabled = () => context?.state === "running";

  function label(on) {
    button.textContent = on ? "Mute sound" : "Enable sound";
    button.setAttribute("aria-pressed", String(on));
  }
  function stop() {
    session++;
    next = 0;
    for (const src of sources) {
      src.disconnect();
      src.stop();
    }
    sources.clear();
  }
  function mute() {
    if (!context) return;
    master.gain.value = 0;
    master.disconnect();
    stop();
    const old = context;
    context = master = null;
    label(false);
    window.dispatchEvent(new Event("soundmute"));
    old.close().catch(() => {});
  }
  button.onclick = async () => {
    if (context) return mute();
    error.textContent = "";
    let opening;
    try {
      opening = new AudioContext();
      master = opening.createGain();
      master.gain.value = 0.45;
      master.connect(opening.destination);
      session++;
      context = opening;
      label(true);
      await opening.resume();
      if (context === opening && !enabled()) throw Error();
    } catch {
      if (opening && context !== opening) return;
      mute();
      error.textContent = "Sound unavailable. Check your browser’s audio settings.";
    }
  };
  window.addEventListener("pagehide", mute);
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) mute();
  });

  function track(source) {
    sources.add(source);
    source.onended = () => {
      source.disconnect();
      sources.delete(source);
    };
  }
  // Keep the 48 kHz render clock. AudioBuffer handles device resampling.
  function bufferSource(left, right) {
    if (!enabled() || !left.length) return;
    const buffer = context.createBuffer(right ? 2 : 1, left.length, 48000);
    buffer.copyToChannel(left, 0);
    if (right) buffer.copyToChannel(right, 1);
    const src = context.createBufferSource();
    src.buffer = buffer;
    src.connect(master);
    track(src);
    return src;
  }
  function clip(left, right) {
    bufferSource(left, right)?.start();
  }
  function pcm(left, right) {
    const src = bufferSource(left, right);
    if (!src) return;
    const now = context.currentTime;
    if (next < now) next = now + 0.035;
    src.start(next);
    next += src.buffer.duration;
  }
  // Short, velocity-sensitive voices for MIDI events and data without a PCM sink.
  function note(key, velocity, duration = 0.34, delay = 0, pan = 0, bright = false) {
    if (!enabled() || !(velocity > 0) || !(key >= 0 && key <= 127) || sources.size >= 96) return;
    const audio = context;
    const src = audio.createOscillator();
    const gain = audio.createGain();
    const stereo = audio.createStereoPanner();
    const t = audio.currentTime + 0.008 + delay;
    stereo.pan.value = pan;
    src.type = bright ? "triangle" : "sine";
    src.frequency.value = 440 * 2 ** ((key - 69) / 12);
    src.connect(gain).connect(stereo).connect(master);
    const level = Math.min(127, velocity) / 550;
    gain.gain.setValueAtTime(0, t);
    gain.gain.linearRampToValueAtTime(level, t + 0.008);
    gain.gain.exponentialRampToValueAtTime(level * 0.38, t + duration * 0.65);
    gain.gain.exponentialRampToValueAtTime(0.0001, t + duration);
    track(src);
    src.start(t);
    src.stop(t + duration + 0.01);
    return () => {
      if (!sources.has(src)) return;
      const now = audio.currentTime;
      gain.gain.cancelScheduledValues(now);
      gain.gain.setTargetAtTime(0, now, 0.004);
      src.stop(now + 0.024);
    };
  }
  return {
    get enabled() { return enabled(); },
    get session() { return session; },
    get queued() { return enabled() ? next - context.currentTime : 0; },
    pcm, clip, note, stop,
  };
})();
