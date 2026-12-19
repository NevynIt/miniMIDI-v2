// Alternate transport for the same command queue. A tab owns one worker or
// one serial port at a time. Nothing in this path opens USB or a microphone.
const simStorage = "miniMIDI.Studio.sim.boot.v1";
function loadSimBoot() {
  try {
    const encoded = localStorage.getItem(simStorage);
    if (encoded) return Uint8Array.from(atob(encoded), (b) => b.charCodeAt(0));
  } catch {
    // Private browsing may disable storage. File projects still work.
  }
  return null;
}
function saveSimBoot(record) {
  try {
    if (record) localStorage.setItem(simStorage, btoa(String.fromCharCode(...record)));
    else localStorage.removeItem(simStorage);
    return true;
  } catch {
    return false;
  }
}
function simWorker(c, port, packets) {
  return new Promise((resolve, reject) => {
    const timer = setTimeout(
      () => reject(Error("The simulation didn't start. Reopen Studio to retry.")),
      12000,
    );
    c.worker.onerror = (e) => {
      clearTimeout(timer);
      if (c.closing) return;
      const error = Error(e.message || "The simulation stopped.");
      reject(error);
      report(error.message);
      disconnect(c);
    };
    c.worker.onmessage = ({ data }) => {
      if (c.closing) return;
      if (data.ready) {
        clearTimeout(timer);
        resolve();
      } else if (data.midi) {
        outputMidi(...data.midi);
      } else if (data.log) {
        for (const line of data.log.split(/\r?\n/)) if (line) notify("line", line);
      } else if (data.answer) {
        if ("boot" in data && !saveSimBoot(data.boot)) return c.pending?.("STORAGE");
        c.pending?.(data.answer);
      }
    };
    c.packets = packets;
    c.worker.postMessage({ port, boot: loadSimBoot() }, [port]);
  });
}
// For plain HTTP lab hosts without AudioWorklet, queue a longer window in
// Web Audio. An ended buffer returns its packet to the worker for refilling.
function bufferedOutput(c, r) {
  const { port1, port2 } = new MessageChannel();
  let next = 0,
    gaps = 0;
  c.fallback = port1;
  port1.onmessage = ({ data }) => {
    if (c.closing) return;
    const buffer = r.ctx.createBuffer(2, data.pcm.length / 2, 48000);
    for (let side = 0; side < 2; side++) {
      const out = buffer.getChannelData(side);
      for (let i = 0; i < out.length; i++) out[i] = data.pcm[2 * i + side] / 32768;
    }
    const source = r.ctx.createBufferSource();
    source.buffer = buffer;
    source.connect(r.monitor);
    source.onended = () => {
      if (c.closing) return;
      data.gaps = gaps;
      port1.postMessage(data, [data.pcm.buffer]);
    };
    if (next <= r.ctx.currentTime) {
      if (next) gaps++;
      next = r.ctx.currentTime + 0.015;
    }
    source.start(next);
    next += buffer.duration;
  };
  return simWorker(c, port2, 16);
}
async function startOutput(c, r) {
  if (!r.ctx.audioWorklet) return bufferedOutput(c, r);
  try {
    await r.ctx.audioWorklet.addModule(
      "data:text/javascript;charset=utf-8," + encodeURIComponent(WORKLET_SOURCE),
    );
  } catch {
    return bufferedOutput(c, r);
  }
  if (c.closing) return;
  const node = new AudioWorkletNode(r.ctx, "studio-output", {
    numberOfInputs: 0,
    numberOfOutputs: 1,
    outputChannelCount: [2],
  });
  node.onprocessorerror = () => {
    report("Audio output stopped. Restart the simulation.");
    disconnect(c);
  };
  node.connect(r.monitor);
  await simWorker(c, node.port, 5);
}
async function simSpeakers(r) {
  speaker.replaceChildren(new Option("System default", "default"));
  if (!r.ctx.setSinkId || !navigator.mediaDevices?.enumerateDevices) return;
  const list = await navigator.mediaDevices.enumerateDevices().catch(() => []);
  if (r !== route) return;
  for (const d of list) {
    if (
      d.kind === "audiooutput" &&
      d.label &&
      d.deviceId &&
      !isPico(d) &&
      !["default", "communications"].includes(d.deviceId)
    )
      speaker.add(new Option(d.label, d.deviceId));
  }
}
async function simSpeaker() {
  const ctx = route.ctx;
  try {
    await ctx.setSinkId(speaker.value === "default" ? "" : speaker.value);
  } catch (e) {
    speaker.value = ctx.sinkId || "default";
    report(e.message);
  }
}
function muteSimulation() {
  const r = route;
  if (!r?.monitor) return;
  const muted = (r.muted = !r.muted);
  r.monitor.gain.setTargetAtTime(muted ? 0 : 1, r.ctx.currentTime, 0.005);
  $("listen").textContent = muted ? "Unmute monitor" : "Mute monitor";
}
const loopHelp = "Loop audio feeds a file into USB L and R.";
let loopId = 0;
function stopLoop() {
  loopId++;
  if (session?.sim) {
    session.worker.postMessage({ clips: null });
    hint.textContent = loopHelp;
  }
  $("loopAudio").textContent = "＋ Loop audio";
  $("stopLoop").hidden = true;
}
$("loopAudio").onclick = () => $("audioFile").click();
$("stopLoop").onclick = stopLoop;
$("audioFile").onchange = async (e) => {
  const file = e.target.files[0],
    c = session;
  e.target.value = "";
  if (!file || !c?.sim) return;
  const id = ++loopId;
  try {
    const audio = await route.ctx.decodeAudioData(await file.arrayBuffer());
    if (c.closing || loopId !== id) return;
    const left = audio.getChannelData(0).slice();
    const right = audio.numberOfChannels > 1 ? audio.getChannelData(1).slice() : left;
    c.worker.postMessage(
      { clips: [left, right] },
      left === right ? [left.buffer] : [left.buffer, right.buffer],
    );
    $("loopAudio").textContent = "↻ " + file.name;
    $("stopLoop").hidden = false;
    hint.textContent = "USB L and R carry your loop. Add X or Y on either strip to hear effects.";
  } catch {
    if (!c.closing && loopId === id) report("Could not decode this audio. Try a WAV or MP3.");
  }
};
function closeSimulation(c) {
  c.worker?.terminate();
  c.fallback?.close();
  releaseOutputs();
  stopLoop();
  $("simFile").hidden = true;
  $("physicalInput").hidden = $("rescan").hidden = false;
  $("plug").disabled = !navigator.serial;
  $("simulate").disabled = $("listen").disabled = false;
  if (midi) ports();
}
$("simulate").onclick = async () => {
  if (session) return disconnect(session);
  stopAudio();
  const c = (session = { sim: true, queue: Promise.resolve() });
  $("simulate").disabled = $("plug").disabled = $("listen").disabled = true;
  $("simulate").textContent = "Starting…";
  try {
    const ctx = new AudioContext({ sampleRate: 48000, latencyHint: "interactive" });
    const r = (route = { ctx, monitor: ctx.createGain(), gain: ctx.createGain() });
    await ctx.resume();
    if (c.closing) return;
    r.gain.gain.value = volume.valueAsNumber / 100;
    r.monitor.connect(r.gain).connect(ctx.destination);
    const bytes = Uint8Array.from(atob("PACKED_WORKER"), (ch) => ch.charCodeAt(0));
    const stream = new Blob([bytes]).stream().pipeThrough(new DecompressionStream("gzip"));
    const url = URL.createObjectURL(
      new Blob([await new Response(stream).arrayBuffer()], { type: "text/javascript" }),
    );
    try {
      if (c.closing) return;
      c.worker = new Worker(url);
      await startOutput(c, r);
    } finally {
      URL.revokeObjectURL(url);
    }
    if (c.closing) return;
    $("physicalInput").hidden = $("rescan").hidden = true;
    $("simFile").hidden = $("monitor").hidden = test.disabled = false;
    $("listen").textContent = "Mute monitor";
    hint.textContent = loopHelp;
    meterSignal(r, r.monitor, "WASM signal");
    simSpeakers(r);
    if (midi) ports();
    const state = await send("status");
    if (state.boot) show(state);
    else await launchSet(5);
    if (!c.closing) {
      // Start the audio clock after recall, so the first project load never
      // competes with the audio thread for the first few buffers.
      c.worker.postMessage({ packets: c.packets });
      c.timer = setInterval(() => poll(c), 250);
    }
  } catch (e) {
    if (!c.closing) report(e.message);
    await disconnect(c);
  } finally {
    $("simulate").disabled = $("listen").disabled = false;
  }
};
window.addEventListener("pagehide", () => {
  if (session?.sim) disconnect(session);
});
