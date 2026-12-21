// All labs on this origin share one preference. Each document still needs
// its own user gesture before opening the monitor, including after Back.
window.LabSound = (() => {
  const button = document.getElementById('sound');
  const error = document.getElementById('sound-error');
  const key = 'minimidi.sound';
  let ctx, gate, enabled = false, listening = false, localOnly = false;

  function context() {
    if (!ctx) {
      ctx = new AudioContext({ sampleRate:48000, latencyHint:'interactive' });
      gate = ctx.createGain();
      gate.gain.value = 0;
      gate.connect(ctx.destination);
    }
    return ctx;
  }
  function monitor(on) {
    if (gate) gate.gain.value = Number(on);
    if (listening === on) return;
    listening = on;
    button.dispatchEvent(new Event('monitorchange'));
  }
  function preference(on) {
    if (!on) monitor(false);
    enabled = on;
    error.hidden = true;
    button.setAttribute('aria-pressed', String(on));
    button.textContent = on ? 'Mute sound' : 'Enable sound';
    button.dispatchEvent(new Event('soundchange'));
  }
  function restore() {
    if (localOnly) return;
    try {
      preference(localStorage.getItem(key) === 'on');
    } catch {
      // Storage can be denied on local files or in private browser contexts.
      // Keep the current page's choice, initially off.
    }
  }
  async function listen() {
    if (!enabled || (listening && ctx.state === 'running')) return;
    try {
      const ready = context().resume();
      monitor(true);
      await ready;
    } catch {
      preference(false);
      error.textContent = 'Sound unavailable. Enable audio in this browser and try again.';
      error.hidden = false;
    }
  }
  button.addEventListener('click', () => {
    preference(!enabled);
    try {
      localStorage.setItem(key, enabled ? 'on' : 'off');
      localOnly = false;
    } catch {
      localOnly = true;
    }
    if (enabled) listen();
  });
  // Unlock synchronously, before a preview starts an asynchronous render or
  // a transport defers its first note to the next animation frame.
  function interact(event) {
    if (!enabled || !event.isTrusted || button.contains(event.target) ||
        event.target.closest?.('a') || event.key === 'Tab' || event.metaKey ||
        event.ctrlKey || event.altKey) return;
    listen();
  }
  for (const type of ['pointerdown', 'keydown', 'click'])
    document.addEventListener(type, interact, true);

  window.addEventListener('storage', event => {
    if (event.key !== key && event.key !== null) return;
    try {
      if (event.storageArea && event.storageArea !== localStorage) return;
    } catch { return; }
    localOnly = false;
    preference(event.key === key && event.newValue === 'on');
  });
  window.addEventListener('pagehide', () => monitor(false));
  window.addEventListener('pageshow', restore);
  restore();

  return {
    context,
    get output() { return gate; },
    get enabled() { return enabled; },
    get listening() { return listening; },
    onChange(fn) { button.addEventListener('soundchange', () => fn(enabled)); },
    onMonitor(fn) { button.addEventListener('monitorchange', () => fn(listening)); },
  };
})();
