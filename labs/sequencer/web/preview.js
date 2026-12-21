// One local preview at a time. Stop invalidates an in-flight render, too.
// The live transport and any exported samples are outside this player.
window.LabPreview = (() => {
  const hz = 48000;
  let active;
  function stop() {
    if (!active) return;
    const {node, button, label} = active;
    active = null;
    if (node) {
      node.disconnect();
      node.stop();
    }
    if (button) button.textContent = label;
  }
  LabSound.onMonitor(on => { if (!on) stop(); });

  async function play({frames, render, position}, button) {
    stop();
    if (!LabSound.listening || !frames) return;
    const run = active = {button, label:button?.textContent};
    if (button) button.textContent = 'Stop preview';
    try {
      const offline = new OfflineAudioContext(2, frames, hz);
      const end = frames / hz;
      const bus = offline.createGain();
      bus.connect(offline.destination);
      bus.gain.setValueAtTime(1, Math.max(0, end - 0.025));
      bus.gain.linearRampToValueAtTime(0, end);
      render(offline, bus);
      const pcm = await offline.startRendering();
      if (run !== active) return;
      const at = position ? position() / hz : 0;
      if (at >= end) return stop();
      const ctx = LabSound.context();
      const node = run.node = ctx.createBufferSource();
      node.buffer = pcm;
      node.connect(LabSound.output);
      node.onended = () => { if (run === active) stop(); };
      node.start(0, at);
    } catch (e) {
      if (run !== active) return;
      stop();
      const message = document.getElementById('sound-error');
      message.textContent = 'Preview unavailable. ' + e.message;
      message.hidden = false;
    }
  }
  function bind(button, score) {
    const update = () => {
      button.disabled = !LabSound.enabled;
      button.title = button.disabled ? 'Enable sound in the header to listen' : '';
    };
    update();
    LabSound.onChange(update);
    button.onclick = () => active?.button === button ? stop() : play(score(), button);
  }
  return {play, stop, bind};
})();
