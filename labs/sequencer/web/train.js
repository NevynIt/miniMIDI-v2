// Browser rehearsal only. No Web Serial, microphone access or external requests.
(() => {
  'use strict';
  const { report, display, $ } = makeStage(send, poll, false);
  const waiting = [];
  let context,
    node,
    gain,
    polling = false;
  function send(line) {
    return new Promise((resolve, reject) => {
      if (!node) return reject(new Error('Start the show first.'));
      waiting.push({ resolve, reject });
      node.port.postMessage(line);
    });
  }
  async function poll() {
    if (polling || context?.state !== 'running') return;
    polling = true;
    try {
      const status = await send('status');
      status.routes = status.routes.map((mask) => mask & 7);
      display(status);
    } catch (e) {
      report(e.message);
    } finally {
      polling = false;
    }
  }
  $('connect').onclick = async () => {
    const button = $('connect');
    button.disabled = true;
    try {
      if (!node) {
        context = new AudioContext({ sampleRate: 48000, latencyHint: 'interactive' });
        await context.resume();
        if (!context.audioWorklet)
          throw Error('Open the downloaded HTML file locally, or use HTTPS or localhost.');
        // Chromium rejects blob worklet URLs from some file:// origins.
        await context.audioWorklet.addModule('data:text/javascript,' + encodeURIComponent(WORKLET_SOURCE));
        const binary = Uint8Array.from(atob(WASM_DATA), (ch) => ch.charCodeAt(0));
        const module = await WebAssembly.compile(binary);
        node = new AudioWorkletNode(context, 'train', {
          numberOfInputs: 0,
          numberOfOutputs: 1,
          outputChannelCount: [2],
          processorOptions: { module },
        });
        node.port.onmessage = ({ data }) => {
          const request = waiting.shift();
          if (data === 'ERR') request.reject(new Error('Unavailable for this step or take.'));
          else request.resolve(data === 'OK' ? data : JSON.parse(data));
        };
        node.onprocessorerror = () => report('The audio processor stopped. Reload this file to restart.');
        const monitor = context.createGain();
        gain = monitor.gain;
        node.connect(monitor).connect(context.destination);
        setInterval(poll, 180);
      } else {
        // Monitoring level changes never stop the transport.
        gain.value = gain.value ? 0 : 1;
      }
      button.textContent = gain.value ? 'Mute monitor' : 'Listen';
      report('');
      await poll();
    } catch (e) {
      report(e.message);
    } finally {
      button.disabled = false;
    }
  };
})();
