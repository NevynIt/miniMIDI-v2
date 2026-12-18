// The input meter measures USB capture. Only the test chime and that
// capture reach the selected speakers, through the same volume control.
let devices, route, chosenSpeaker;
const input = $("capture"),
  speaker = $("speaker"),
  test = $("testSpeaker");
const volume = $("monitorVolume"),
  hint = $("monitorHint");
const isPico = (d) => /mini[\s_-]*midi|cafe:4052/i.test(d.label);
const sameDevice = (a, b) => a.groupId && a.groupId === b.groupId;
const stopTracks = (s) => s?.getTracks().forEach((t) => t.stop());

function closeRoute() {
  const old = route;
  route = null;
  test.disabled = true;
  $("signal").value = 0;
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
async function listen() {
  if (devices) return stopAudio();
  const next = (devices = {});
  $("listen").textContent = "Cancel";
  try {
    let captureAllowed = true;
    try {
      const consent = await navigator.mediaDevices.getUserMedia({ audio: true });
      stopTracks(consent);
    } catch {
      captureAllowed = false;
    }
    const list = await navigator.mediaDevices.enumerateDevices();
    if (devices !== next) return;
    const tagged = list.filter(isPico);
    const physical = list.filter((d) => d.deviceId && !["default", "communications"].includes(d.deviceId));
    const sources = physical.filter((d) => d.kind === "audioinput");
    const pico = sources.filter(isPico);
    next.inputs = pico.length ? pico : sources;
    const separate = (d) => !isPico(d) && !tagged.some((p) => sameDevice(p, d));
    next.outputs = AudioContext.prototype.setSinkId
      ? physical.filter((d) => d.kind === "audiooutput" && separate(d))
      : [];
    const system = list.find((d) => d.kind === "audiooutput" && d.deviceId === "default");
    // Opaque system aliases cannot prove which speakers are connected. Keep
    // them available for an explicit choice, never auto-route Pico audio there.
    if (system && separate(system)) {
      const linked = next.outputs.find((d) => sameDevice(d, system));
      const name = linked?.label || system.label.replace(/^Default\s*[-–—:]?\s*/i, "");
      next.knownDefault = !!linked || (!!name && name !== system.label);
      next.outputs.unshift({
        deviceId: "default",
        groupId: system.groupId,
        label: name ? "System default · " + name : "System default",
      });
    } else if (!system && !next.outputs.length && !tagged.length && !captureAllowed) {
      next.outputs.unshift({ deviceId: "default", label: "System default" });
    }
    choices(input, "Choose Pico input", next.inputs);
    if (pico.length === 1 && captureAllowed) input.value = pico[0].deviceId;
    outputs();
    next.noInput = captureAllowed
      ? "Select the Pico line input to hear the board."
      : "Allow microphone access and reopen Listen to hear the Pico.";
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

async function monitor() {
  closeRoute();
  const id = input.value,
    out = speaker.value;
  hint.textContent =
    speaker.options.length > 1
      ? "Choose speakers or headphones separate from the Pico."
      : "Connect separate speakers, then reopen Listen in Chrome or Edge.";
  if (!out) return;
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
        deviceId: { exact: id },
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
    const meter = ctx.createAnalyser();
    ctx.createMediaStreamSource(stream).connect(meter).connect(r.gain);
    const data = new Float32Array(meter.fftSize);
    hint.textContent = "Silent? Test speakers, then change Play through. Keep the output off the Pico.";
    r.timer = setInterval(() => {
      meter.getFloatTimeDomainData(data);
      let peak = 0;
      for (const x of data) peak = Math.max(peak, Math.abs(x));
      $("signal").value = Math.sqrt(peak);
      $("audible").textContent = peak > 0.00025 ? "Pico signal" : "Listening";
    }, 130);
  } catch (e) {
    if (route !== r) return;
    if (!r.gain) closeRoute();
    else stopTracks(r.stream);
    hint.textContent = (r.gain ? "Choose a different input. " : "Choose another output. ") + e.message;
  }
}
input.onchange = () => {
  outputs();
  monitor();
};
speaker.onchange = () => {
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
    for (const [offset, hz] of [
      [0, 523.25],
      [0.22, 783.99],
    ]) {
      const osc = r.ctx.createOscillator(),
        envelope = r.ctx.createGain();
      const start = t + offset;
      osc.frequency.value = hz;
      envelope.gain.setValueAtTime(0, start);
      envelope.gain.linearRampToValueAtTime(0.12, start + 0.015);
      envelope.gain.exponentialRampToValueAtTime(0.0001, start + 0.31);
      osc.connect(envelope).connect(r.gain);
      osc.start(start);
      osc.stop(start + 0.32);
    }
    hint.textContent = "Two soft notes. If silent, choose another output or check the PC volume mixer.";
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
