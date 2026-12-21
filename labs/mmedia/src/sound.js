// One output for the whole workbench. Nothing creates a context on page load
// or on opt-in. Readers of sampler.js also run in Node without a document.
let context,
  bus,
  enabled = false,
  change = 0;
const stops = new Set();

export function audio() {
  if (!context) {
    context = new AudioContext({ latencyHint: "interactive" });
    bus = context.createGain();
    bus.gain.value = enabled ? 1 : 0;
    bus.connect(context.destination);
  }
  return context;
}

export const output = () => bus;
export const soundEnabled = () => enabled;
export const soundRevision = () => change;
export function onSilence(stop) {
  stops.add(stop);
  return () => stops.delete(stop);
}

export function initSound() {
  const button = document.getElementById("sound");
  function set(on) {
    if (enabled === on) return;
    ++change;
    // Cut output before cancelling sources, timers, pending loads and MIDI.
    // A silent transport must never become audible just by enabling sound.
    if (bus) bus.gain.value = 0;
    enabled = on;
    for (const stop of stops) stop();
    if (bus && enabled) bus.gain.value = 1;
    button.setAttribute("aria-pressed", String(on));
    button.querySelector("span").textContent = on
      ? "Mute sound"
      : "Enable sound";
  }
  button.onclick = () => set(!enabled);
  window.addEventListener("pagehide", () => set(false));
}

// A native modal makes everything outside it inert. Move the real controls
// into its header so there is only one home link and one sound button.
export function dialogHeader(dialog) {
  const brand = document.querySelector("a.brand");
  const sound = document.getElementById("sound");
  const header = dialog.querySelector("header");
  header.prepend(brand);
  header.lastElementChild.before(sound);
  dialog.addEventListener(
    "close",
    () => {
      if (!dialog.open && dialog.contains(sound)) {
        document.querySelector("main .identity").prepend(brand);
        document.querySelector("main > header").append(sound);
      }
    },
    { once: true },
  );
}

// Rendered previews share scheduling, cancellation and a cursor tied to the
// Web Audio clock. A later stop also invalidates a render still in flight.
export function pcmPreview(button, title, render, progress, status) {
  let token = 0,
    active = false,
    node,
    raf;
  function label(running) {
    active = running;
    button.textContent = running ? "■ Stop" : "▶ Play";
    button.setAttribute("aria-label", (running ? "Stop " : "Play ") + title);
  }
  const hint = "Enable sound in the header, then press Play.";
  function stop() {
    if (status.textContent === hint) status.textContent = "";
    token++;
    cancelAnimationFrame(raf);
    if (node) {
      node.onended = null;
      node.stop();
      node.disconnect();
      node = null;
    }
    label(false);
    progress(null);
  }
  label(false);
  onSilence(stop);
  button.onclick = async () => {
    if (active) return stop();
    if (!enabled) {
      status.textContent = hint;
      return;
    }
    const current = ++token;
    label(true);
    status.textContent = "";
    try {
      const ctx = audio();
      await ctx.resume();
      if (current !== token) return;
      const { pcm, rate } = await render();
      if (current !== token) return;
      const buffer = ctx.createBuffer(pcm.length, pcm[0].length, rate);
      pcm.forEach((samples, i) => {
        const channel = buffer.getChannelData(i);
        for (let j = 0; j < samples.length; j++)
          channel[j] = samples[j] / 65536;
      });
      node = ctx.createBufferSource();
      node.buffer = buffer;
      node.connect(output());
      node.onended = stop;
      const start = ctx.currentTime;
      node.start(start);
      function tick() {
        progress(Math.min(buffer.duration, ctx.currentTime - start));
        raf = requestAnimationFrame(tick);
      }
      tick();
    } catch (error) {
      if (current !== token) return;
      stop();
      status.textContent = "Preview unavailable. " + error.message;
    }
  };
  return stop;
}
