// Only transports requests, displays replies and monitors the board's real USB audio.
(() => {
  'use strict';
  const { report, display, $ } = makeStage(send, poll, true);
  let port,
    reader,
    writer,
    current,
    timer,
    polling = false,
    tail = Promise.resolve();
  async function close(message = '') {
    clearInterval(timer);
    const device = port,
      input = reader,
      output = writer;
    port = reader = writer = null;
    current?.reject(new Error('Pico disconnected'));
    display(null);
    if (message) report(message);
    try {
      await input?.cancel();
    } catch {}
    try {
      input?.releaseLock();
    } catch {}
    try {
      output?.releaseLock();
    } catch {}
    try {
      await device?.close();
    } catch {}
  }

  async function read(input) {
    const decoder = new TextDecoder();
    let buffer = '';
    try {
      while (reader === input) {
        const { done, value } = await input.read();
        if (done || reader !== input) break;
        buffer += decoder.decode(value, { stream: true });
        const lines = buffer.split('\n');
        buffer = lines.pop();
        for (const raw of lines) {
          const line = raw.trim();
          if (!current) continue;
          if (line === 'OK') current.resolve(line);
          else if (line === 'ERR') current.reject(new Error('Unavailable for this step or take.'));
          else if (line.startsWith('{')) current.resolve(JSON.parse(line));
        }
      }
    } catch {}
    if (reader === input) await close('Pico disconnected. Reconnect to read the score.');
  }

  function send(line) {
    const link = writer;
    const run = () =>
      new Promise((resolve, reject) => {
        if (!link || link !== writer) return reject(new Error('Connect Pico first.'));
        const timeout = setTimeout(
          () => close('No reply from Night Train. Reconnect the sequencer.'),
          2500,
        );
        const finish = (fn) => (value) => {
          clearTimeout(timeout);
          current = null;
          fn(value);
        };
        current = { resolve: finish(resolve), reject: finish(reject) };
        link.write(new TextEncoder().encode('@' + line + '\n')).catch((e) => {
          if (link === writer) close(e.message);
        });
      });
    const result = tail.then(run);
    tail = result.catch(() => {});
    return result;
  }

  async function poll() {
    if (!port || polling) return;
    polling = true;
    try {
      const s = await send('status');
      if (!s?.show || !s.seq) throw Error('This port is not a Night Train sequencer.');
      if (port) display(s);
    } catch (e) {
      if (port) await close(e.message);
    } finally {
      polling = false;
    }
  }
  $('connect').onclick = async () => {
    if (!navigator.serial) return report('Web Serial needs desktop Chrome or Edge.');
    $('connect').disabled = true;
    report('');
    try {
      if (port) return await close();
      port = await navigator.serial.requestPort({
        filters: [{ usbVendorId: 0xcafe, usbProductId: 0x4111 }],
      });
      await port.open({ baudRate: 115200 });
      await port.setSignals({ dataTerminalReady: true });
      writer = port.writable.getWriter();
      reader = port.readable.getReader();
      read(reader);
      await poll();
      if (port) timer = setInterval(poll, 250);
    } catch (e) {
      await close(e.name === 'NotFoundError' ? '' : e.message);
    } finally {
      $('connect').disabled = false;
    }
  };
  // Request microphone permission only on Listen. Never monitor an unrelated input by default.
  let stream;
  const audio = new Audio();
  audio.muted = true;
  LabSound.onMonitor((on) => { audio.muted = !on; });
  function silence() {
    audio.pause();
    audio.srcObject = null;
    stream?.getTracks().forEach((t) => t.stop());
    stream = null;
    $('listen').textContent = 'USB input';
    $('listen').classList.remove('active');
    $('monitor').hidden = true;
  }
  async function listen() {
    try {
      const id = $('source').value;
      if (!id) return report('Choose the Pico audio input.');
      stream = await navigator.mediaDevices.getUserMedia({
        audio: {
          deviceId: { exact: id },
          echoCancellation: false,
          autoGainControl: false,
          noiseSuppression: false,
          channelCount: 2,
          sampleRate: 48000,
        },
      });
      stream.getAudioTracks()[0].onended = silence;
      audio.srcObject = stream;
      await audio.play();
      $('listen').textContent = 'Disconnect input';
      $('listen').classList.add('active');
      $('monitor').hidden = true;
      report('');
    } catch (e) {
      silence();
      report(e.message);
    }
  }
  $('openInput').onclick = listen;
  $('listen').onclick = async () => {
    if (stream || !$('monitor').hidden) return silence();
    if (!navigator.mediaDevices)
      return report('Monitor miniMIDI Sequencer as a USB audio input in your DAW.');
    $('listen').disabled = true;
    try {
      const permission = await navigator.mediaDevices.getUserMedia({ audio: true });
      let devices;
      try {
        devices = await navigator.mediaDevices.enumerateDevices();
      } finally {
        permission.getTracks().forEach((t) => t.stop());
      }
      const inputs = devices.filter(
        (d) => d.kind === 'audioinput' && !['default', 'communications'].includes(d.deviceId),
      );
      const matches = inputs.filter((d) => /miniMIDI Sequencer|Night Train/i.test(d.label));
      $('source').replaceChildren(
        new Option('Choose input', ''),
        ...inputs.map((d) => new Option(d.label, d.deviceId)),
      );
      if (matches.length === 1) {
        $('source').value = matches[0].deviceId;
        await listen();
      } else {
        $('monitor').hidden = false;
        $('listen').textContent = 'Cancel';
        report('Select the Pico input. Use headphones or computer speakers for playback.');
      }
    } catch (e) {
      report(e.message);
    } finally {
      $('listen').disabled = false;
    }
  };
  window.addEventListener('pagehide', silence);
})();
