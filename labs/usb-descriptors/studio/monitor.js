// USB capture and the WASM sink share the output meters, gain and speaker test.
let devices, route, chosenSpeaker;
const input = $("capture"),
  speaker = $("speaker"),
  test = $("testSpeaker");
const volume = $("monitorVolume"),
  hint = $("monitorHint");
const inputMeters = [$("signal"), $("signalR")];
const isPico = (d) => /mini[\s_-]*midi|cafe:4052/i.test(d.label);
const sameDevice = (a, b) => a.groupId && a.groupId === b.groupId;
const stopTracks = (s) => s?.getTracks().forEach((t) => t.stop());

function closeRoute() {
  const old = route;
  route = null;
  test.disabled = true;
  for (const meter of inputMeters) meter.value = 0;
  $("audible").textContent = "Off";
  if (!old) return;
  clearInterval(old.timer);
  stopTracks(old.stream);
  old.ctx?.close();
}
function stopAudio() {
  devices = null;
  closeRoute();
  $("monitor").hidden = true;
  $("listen").textContent = "Listen";
}
function choices(el, name, entries) {
  el.replaceChildren(new Option(name, ""), ...entries.map((d) => new Option(d.label, d.deviceId)));
}
function outputs() {
  const src = devices.inputs.find((d) => d.deviceId === input.value);
  const allowed = devices.outputs.filter((d) => !src || !sameDevice(src, d));
  const preferred = allowed.find((d) => d.deviceId === "default");
  const named = allowed.filter((d) => d !== preferred);
  choices(speaker, allowed.length ? "Choose speakers" : "No separate output", allowed);
  if (allowed.some((d) => d.deviceId === chosenSpeaker)) speaker.value = chosenSpeaker;
  else if (preferred && devices.knownDefault) speaker.value = "default";
  else if (named.length === 1) speaker.value = named[0].deviceId;
  else if (!src && preferred) speaker.value = "default"; // Test only. Recheck when choosing input.
}
function captureError(error) {
  switch (error.name) {
    case "NotAllowedError":
    case "SecurityError":
      return "Allow microphone access in the browser and Windows, then click Rescan.";
    case "NotFoundError":
      return "No recording device found. Connect the Pico, then click Rescan.";
    case "NotReadableError":
      return "Could not open the input. Close other audio apps and click Rescan.";
    default:
      return error.message || "Could not open the input. Click Rescan to retry.";
  }
}

async function scanAudio(next) {
  const media = navigator.mediaDevices;
  if (!media?.getUserMedia || !media.enumerateDevices)
    throw Error("Open this page in desktop Chrome or Edge to use audio.");
  let grant;
  try {
    try {
      grant = await media.getUserMedia({ audio: true });
    } catch (e) {
      next.error = captureError(e);
    }
    if (devices !== next) return;
    // A temporary grant can expose names and IDs only while its track is live.
    // Never connect this permission stream to the monitor.
    const list = await media.enumerateDevices();
    if (devices !== next) return;
    const track = grant?.getAudioTracks()[0];
    const systemInput = list.find((d) => d.kind === "audioinput" && d.deviceId === "default");
    const tagged = list.filter(isPico);
    const physical = list.filter((d) => d.deviceId && !["default", "communications"].includes(d.deviceId));
    const sources = physical.filter((d) => d.kind === "audioinput");
    const pico = sources.filter(isPico);
    next.inputs = (pico.length ? pico : sources).map((d, i) => ({
      label: d.label || "Audio input " + (i + 1),
      deviceId: d.deviceId,
      groupId: d.groupId,
    }));
    if (!next.inputs.length && grant) {
      // A file origin can still have anonymous entries. Opening the OS input
      // is an explicit choice, since it may be a microphone instead of USB.
      next.inputs.push({
        deviceId: "default",
        groupId: systemInput?.groupId || track?.getSettings().groupId,
        label: "System input · " + (systemInput?.label || track?.label || "set to miniMIDI on PC"),
      });
      next.fallback = true;
    }
    const separate = (d) => !isPico(d) && !tagged.some((p) => sameDevice(p, d));
    next.outputs = AudioContext.prototype.setSinkId
      ? physical
          .filter((d) => d.kind === "audiooutput" && separate(d))
          .map((d, i) => ({
            label: d.label || "Audio output " + (i + 1),
            deviceId: d.deviceId,
            groupId: d.groupId,
          }))
      : [];
    const speakers = list.filter((d) => d.kind === "audiooutput");
    const system = speakers.find((d) => d.deviceId === "default");
    if (system && separate(system)) {
      const linked = next.outputs.find((d) => sameDevice(d, system));
      const name = linked?.label || system.label.replace(/^Default\s*[-–—:]?\s*/i, "");
      next.knownDefault = !!linked || (!!name && name !== system.label);
      next.outputs.unshift({
        deviceId: "default",
        groupId: system.groupId,
        label: name ? "System default · " + name : "System default",
      });
    } else if (!system && !next.outputs.length && (!speakers.length || speakers.some(separate))) {
      // An anonymous browser output still supports a local speaker test.
      // Do not invent a default if every visible output belongs to the Pico.
      next.outputs.push({ deviceId: "default", label: "System default" });
    }
    choices(input, next.error ? "Input unavailable" : "Choose Pico input", next.inputs);
    if (pico.length === 1 && grant) input.value = pico[0].deviceId;
    outputs();
    next.noInput =
      next.error ||
      (next.fallback
        ? "Set your PC input to miniMIDI and output to speakers, then choose System input."
        : "Select the Pico line input to hear the board.");
  } finally {
    stopTracks(grant);
  }
}
async function listen() {
  if (devices) return stopAudio();
  const next = (devices = {});
  $("listen").textContent = "Cancel";
  try {
    await scanAudio(next);
    if (devices !== next) return;
    $("monitor").hidden = false;
    $("listen").textContent = "Mute monitor";
    await monitor();
  } catch (e) {
    if (devices === next) {
      stopAudio();
      report(e.message);
    }
  }
}
$("rescan").onclick = () => {
  stopAudio();
  listen();
};

async function monitor() {
  closeRoute();
  const id = input.value,
    out = speaker.value;
  hint.textContent =
    speaker.options.length > 1
      ? "Choose speakers or headphones separate from the Pico."
      : "Connect separate speakers, then reopen Listen in Chrome or Edge.";
  if (!out) {
    if (devices.error) hint.textContent = devices.error;
    return;
  }
  const r = (route = {});
  hint.textContent = "Connecting…";
  try {
    const ctx = (r.ctx = new AudioContext({ latencyHint: "interactive" }));
    await ctx.resume();
    if (route !== r) return;
    // Leave the browser's normal playback path untouched for System default.
    if (out !== "default") await ctx.setSinkId(out);
    if (route !== r) return;
    r.gain = ctx.createGain();
    r.gain.gain.value = volume.valueAsNumber / 100;
    r.gain.connect(ctx.destination);
    test.disabled = false;
    if (!id) {
      hint.textContent = devices.noInput;
      return;
    }
    const stream = await navigator.mediaDevices.getUserMedia({
      audio: {
        ...(id === "default" ? {} : { deviceId: { exact: id } }),
        channelCount: 2,
        echoCancellation: false,
        autoGainControl: false,
        noiseSuppression: false,
      },
    });
    if (route !== r) {
      stopTracks(stream);
      return;
    }
    r.stream = stream;
    const track = stream.getAudioTracks()[0];
    const dest = devices.outputs.find((d) => d.deviceId === out);
    if (track && dest && sameDevice(track.getSettings(), dest))
      throw Error("The input and output are the same device. Choose separate speakers.");
    const source = ctx.createMediaStreamSource(stream);
    source.connect(r.gain);
    const mono = track.getSettings().channelCount === 1;
    meterSignal(r, source, id === "default" ? "Input signal" : "Pico signal", mono);
    hint.textContent = mono
      ? "Mono input. Choose a stereo line input in Windows, then click Rescan."
      : "Compare these meters with Master. Test speakers plays left, then right.";
  } catch (e) {
    if (route !== r) return;
    if (!r.gain) closeRoute();
    else stopTracks(r.stream);
    hint.textContent = r.gain ? captureError(e) : "Choose another output. " + e.message;
  }
}
function meterSignal(r, source, label, mono = false) {
  const ctx = r.ctx;
  // Sample the channels separately, off the playback path. A single
  // analyser downmixes its waveform, hiding a missing or inverted side.
  const split = source.connect(ctx.createChannelSplitter(2));
  const analysers = inputMeters.map((_, side) => split.connect(ctx.createAnalyser(), side));
  const data = new Float32Array(analysers[0].fftSize);
  r.timer = setInterval(() => {
    let active = false;
    for (const [side, analyser] of analysers.entries()) {
      analyser.getFloatTimeDomainData(data);
      let peak = 0;
      for (const x of data) peak = Math.max(peak, Math.abs(x));
      inputMeters[side].value = Math.sqrt(peak);
      if (peak > 0.00025) active = true;
    }
    $("audible").textContent = mono ? "Mono input" : active ? label : "Listening";
  }, 130);
}
input.onchange = () => {
  outputs();
  monitor();
};
speaker.onchange = () => {
  if (session?.sim) return simSpeaker();
  chosenSpeaker = speaker.value;
  monitor();
};
volume.oninput = () => {
  if (route?.gain) route.gain.gain.setTargetAtTime(volume.valueAsNumber / 100, route.ctx.currentTime, 0.01);
};
test.onclick = async () => {
  const r = route;
  if (!r?.gain) return;
  if (!volume.valueAsNumber) {
    hint.textContent = "Raise Monitor volume to hear the test.";
    return;
  }
  try {
    await r.ctx.resume();
    if (route !== r) return;
    const t = r.ctx.currentTime;
    const stereo = r.ctx.createChannelMerger(2);
    stereo.connect(r.gain);
    for (const [side, hz] of [523.25, 783.99].entries()) {
      const osc = r.ctx.createOscillator(),
        envelope = r.ctx.createGain();
      const start = t + side * 0.45;
      osc.frequency.value = hz;
      envelope.gain.setValueAtTime(0, start);
      envelope.gain.linearRampToValueAtTime(0.12, start + 0.015);
      envelope.gain.exponentialRampToValueAtTime(0.0001, start + 0.31);
      osc.connect(envelope).connect(stereo, 0, side);
      if (side === 1) osc.onended = () => stereo.disconnect();
      osc.start(start);
      osc.stop(start + 0.32);
    }
    hint.textContent = "Low note on the left, then high on the right. Missing one? Check your PC balance.";
  } catch (e) {
    if (route === r) hint.textContent = e.message;
  }
};
navigator.mediaDevices?.addEventListener("devicechange", () => {
  chosenSpeaker = null;
  if (!devices?.outputs) return;
  stopAudio();
  report("Audio devices changed. Press Listen to pick your speakers again.");
});
window.addEventListener("pagehide", stopAudio);
