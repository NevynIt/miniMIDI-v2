"use strict";
const $ = id => document.getElementById(id);
const main = document.querySelector("main");
const START = 264000, CUE = 288000, PERIOD = 153600, BLOCK = 64, RATE = 48000;
const hex = n => n.toString(16).padStart(8, "0").toUpperCase();
const count = n => n.toLocaleString("en-US");
const canvas = document.querySelector("canvas");
const ctx = canvas.getContext("2d");
const slots = ["synth", "effect"].map((id, i) => {
  const panel = $(id);
  return {
    i, source: panel.querySelector("textarea"), menu: panel.querySelector("select"),
    load: panel.querySelector("button"), ids: panel.querySelectorAll("b"),
    match: panel.querySelector(".match"), status: panel.querySelector(".compile"),
    error: "", mask: 1 << i
  };
});
let engine, pending, undo, staged, timer, tickAt, audio, playAt, failed, comparison;
let mode = "paused";
let active, switchFrame = 0;
const read = i => engine._read_edit(i) >>> 0;
const text = addr => engine.UTF8ToString(addr);
const source = n => text(engine._source(n));
const select = () => +$("target").value;
const policies = ["New notes", "State transfer", "Crossfade"];
const names = ["", "A", "X", "A + X"];
const peaks = [new Int16Array(PERIOD/BLOCK), new Int16Array(PERIOD/BLOCK)];

function feedback(message, error = false) {
  $("feedback").textContent = message;
  $("feedback").classList.toggle("error", error);
}
function log(message, frame = read(0)) {
  const row = document.createElement("li");
  row.textContent = count(frame) + "  ·  " + message;
  $("events").prepend(row);
  if ($("events").children.length > 6) $("events").lastChild.remove();
}
function showEditors() {
  const state = read(1);
  for (const slot of slots) {
    const { i, ids, error, status, match, mask } = slot;
    const identical = !error && read(2+i) === read(4+i);
    ids[0].textContent = hex(read(2+i));
    ids[1].textContent = error ? "—" : hex(read(4+i));
    match.textContent = error ? "Invalid draft" : identical ? "Source matches" : "Draft differs";
    match.classList.toggle("same", identical);
    status.classList.toggle("error", Boolean(error));
    status.textContent = error || (read(6+i) + " bytes · " +
      (staged & mask ? (pending ? "Queued" : "Staged in RAM") : "Compiled locally"));
    slot.source.readOnly = slot.menu.disabled = slot.load.disabled = state === 2;
  }
}
function refresh() {
  const state = read(1), now = read(0);
  $("frame").textContent = "Frame " + count(now);
  $("voices").textContent = read(18) + " / 6 voices" + (read(14) ? " · " + read(14) + " on prior image" : "");
  $("memory").textContent = "WASM heap · " + count(read(24)) + " B" +
    (read(20) ? " · Stage peak " + count(read(20)) + " B" : "") + " · Render heap ops " + read(21);
  $("transport").textContent = ({ paused: "Paused", silent: "Silent run", audio: "Listening" })[mode] +
    " · " + (((now - START) % PERIOD) / RATE).toFixed(2) + " s";
  $("phase").textContent = failed ? "Fault" : ["Active", "Staged", "Queued", read(15) ? "Fading" : "Ringing out"][state];
  $("run").textContent = mode === "paused" ? "Run silent" : "Pause";
  $("listen").textContent = mode === "audio" ? "Stop listening" : "▶ Listen";
  $("run").disabled = $("listen").disabled = failed;
  $("step").disabled = failed || mode !== "paused";
  $("stage").textContent = ["","Stage A","Stage X","Stage both"][select()];
  $("target").disabled = state === 2;
  $("stage").disabled = failed || state !== 0 || slots.some(s => (select() & s.mask) && s.error);
  $("activate").disabled = failed || state !== 1;
  $("undo").disabled = failed || !undo || !read(13) || !(state === 0 || (state === 3 && undo.policy === 0));
  $("discard").hidden = state !== 1;
  $("policy").disabled = $("boundary").disabled = state === 2;
  draw(now);
}
function draw(now) {
  const scale = window.devicePixelRatio || 1;
  const w = canvas.clientWidth, h = canvas.clientHeight;
  if (canvas.width !== Math.round(w * scale) || canvas.height !== Math.round(h * scale)) {
    canvas.width = Math.round(w * scale);
    canvas.height = Math.round(h * scale);
  }
  ctx.setTransform(scale, 0, 0, scale, 0, 0);
  ctx.clearRect(0, 0, w, h);
  const x = t => (t - START) % PERIOD * w / PERIOD;
  function line(a,b,c,d,color) {
    ctx.strokeStyle = color;
    ctx.beginPath(); ctx.moveTo(a,b); ctx.lineTo(c,d); ctx.stroke();
  }
  for(let t = START; t < START + PERIOD; t += 12000)
    line(x(t), 0, x(t), h, "#202930");
  line(0, h/2, w, h/2, "#283138");
  for (const [i, values] of peaks.entries()) {
    const y = h*(i ? .75 : .25);
    const unit = h*.205 / Math.max(1000, ...values);
    ctx.fillStyle = i ? "#bca5f9" : "#7fdfbd";
    const step = values.length/w;
    for (let a = 0; a < w; a++) {
      let high = 0;
      for(let j = Math.floor(a*step); j < (a+1)*step; ++j) high = Math.max(high,values[j] || 0);
      const dy = Math.max(.5,high*unit);
      ctx.fillRect(a,y-dy,1,dy*2);
    }
  }
  line(x(CUE),0,x(CUE),h,"#ffbf78");
  if (pending || switchFrame) {
    const pos = x(pending ? read(10) : switchFrame);
    ctx.setLineDash([4,3]); line(pos,0,pos,h,"#ffd8b1"); ctx.setLineDash([]);
  }
  const pos = x(now);
  line(pos,0,pos,h,"white");
  ctx.fillStyle="white"; ctx.fillRect(pos-3,0,6,6);
}
function compile(s) {
  discard();
  // Keep the text copy into the WASM stack bounded even for a large paste.
  s.error = s.source.value.length > 8192 ? "Draft exceeds 8192 source bytes" :
    engine.ccall("assemble_edit","string",["number","string"],[s.i,s.source.value]);
  if(s.error) feedback("Draft failed to compile. Active images are unchanged.",true);
  else if (!slots.some(other => other.error)) feedback("Drafts compiled. Stage to run Studio validation.");
  showEditors();
  refresh();
}
function discard() {
  if (read(1) !== 1) return;
  engine._cancel_edit();
  staged = 0;
  feedback("Stage cleared. Playback and rollback are unchanged.");
  showEditors();
  refresh();
}
function stage() {
  const mask = select(), error = text(engine._stage_edit(mask));
  if(error) {
    feedback(error,true);
    log("Rejected " + names[mask] + " · " + error);
  } else {
    staged = mask;
    const info = read(9) ? "Layouts match. Choose a switch point." : "Different layouts. Use new notes or crossfade.";
    feedback("Validated " + names[mask] + ". " + info);
    log("Staged " + names[mask] + " · peak " + count(read(20)) + " B");
  }
  showEditors();
  refresh();
}
function schedule(rollback) {
  const now = read(0);
  const boundary = $("boundary").value;
  const beat = START + (Math.floor((now - START) / 24000) + 1) * 24000;
  const cue = CUE + Math.ceil((now - CUE) / PERIOD) * PERIOD;
  const frame = boundary === "cue" ? cue : boundary === "beat" ? beat : now;
  const change = rollback ? undo : {
    mask: staged, policy: +$("policy").value,
    sources: slots.map(s => (staged & s.mask) ? s.source.value : active[s.i])
  };
  const error = text(engine._schedule_edit(frame, change.policy, Number(rollback)));
  if(error) { feedback(error, true); return; }
  pending = { ...change, rollback };
  feedback((rollback ? "Revert" : "Activation") + " scheduled for frame " + count(frame) + ".");
  showEditors();
  if (mode === "paused") {
    // Inside a stopped transport, render up to and including the entire transition.
    const end = frame + (change.policy === 2 ? 256 : BLOCK);
    while (read(0) < end && !failed) render();
  }
  refresh();
}
function committed() {
  const {mask, policy, sources, rollback} = pending;
  undo = rollback ? null : { mask, policy, sources: active };
  active = sources;
  staged = 0;
  pending = null;
  switchFrame = read(12);
  const result = (rollback ? "Reverted " : "Activated ") + names[mask] + " · " + policies[policy];
  log(result + " · " + hex(read(2)) + " / " + hex(read(3)), switchFrame);
  feedback(result + " at frame " + count(switchFrame) + ".");
  showEditors();
}
function render(channels, offset) {
  const pos = ((read(0) - START) % PERIOD)/BLOCK;
  const ptr = engine._audio_block(1);
  if (!ptr) {
    failed = true; pause();
    feedback("The running patch faulted. Reset to restore Glass Tide and Velvet.", true);
    return;
  }
  for (let c=0;c<2;++c) {
    let high = 0;
    for (let i=0;i<BLOCK;++i) {
      const sample = engine.HEAP16[(ptr>>1)+c*BLOCK+i];
      high = Math.max(high,Math.abs(sample));
      if (channels) channels[c][offset+i] = sample / 131072;
    }
    peaks[c][pos] = Math.min(32767, high);
  }
  if (pending && read(1) !== 2) committed();
}
function tick() {
  if (mode === "audio") {
    // Buffer the browser audition independently from the renderer's 64-frame boundaries.
    const horizon = audio.currentTime + 0.075;
    while (playAt < horizon) {
      const buf = audio.createBuffer(2, 1024, RATE);
      const channels = [buf.getChannelData(0),buf.getChannelData(1)];
      for (let k=0;k<buf.length;k+=BLOCK) {
        render(channels,k);
        if(failed) return;
      }
      const node = audio.createBufferSource();
      node.buffer = buf;
      node.connect(labSound.output(audio));
      playAt = Math.max(audio.currentTime, playAt);
      node.start(playAt);
      playAt += buf.duration;
    }
  } else if (mode === "silent") {
    const now = performance.now();
    const steps = Math.min(150, Math.floor((now-tickAt)*RATE/1000/BLOCK));
    for (let k=0;k<steps && !failed;k++) render();
    tickAt += steps*1000*BLOCK/RATE;
  }
  refresh();
}
function showProbes() {
  for (const button of document.querySelectorAll("[data-probe]")) {
    const ptr = engine._hold_test(+button.dataset.probe);
    if (!ptr) throw Error("The held chord test failed to render");
    const pcm = engine.HEAP16.slice(ptr >> 1, (ptr >> 1) + 1200 * BLOCK);
    const wave = document.createElement("canvas");
    wave.width = 1200;
    wave.height = 96;
    wave.setAttribute("aria-label", button.textContent + " amplitude");
    button.after(wave);
    const c = wave.getContext("2d");
    c.fillStyle = +button.dataset.probe === 3 ? "#ffbf78" : "#7fdfbd";
    let gaps = 0;
    const cue = (CUE - START)/BLOCK;
    for (let b=0;b<wave.width;b++) {
      let pv = 0;
      for(let j=0;j<BLOCK;j++) pv = Math.max(pv,Math.abs(pcm[b*BLOCK+j]));
      if (b >= cue && b < cue + 188 && !pv) gaps++;
      const h = Math.min(47, pv/256);
      c.fillRect(b,48-h,1,2*h);
    }
    c.fillStyle = "#ffbf78";
    c.fillRect(cue,0,5,96);
    button.closest("td").nextElementSibling.textContent = gaps+" / 188";
    button.onclick = async () => {
      const wasPlaying = comparison === button;
      pause();
      if (wasPlaying) return;
      try {
        const opened = new AudioContext();
        audio = opened;
        comparison = button;
        button.setAttribute("aria-pressed","true");
        await opened.resume();
        if (opened !== audio) return;
        const buffer = opened.createBuffer(1,pcm.length,RATE);
        const mono = buffer.getChannelData(0);
        for (let i=0;i<pcm.length;++i) mono[i] = pcm[i]/131072;
        const player = opened.createBufferSource();
        player.buffer = buffer;
        player.connect(labSound.output(opened));
        player.onended = () => { if (audio === opened) pause(); };
        player.start();
        $("probeStatus").textContent = button.textContent+" · "+gaps+" silent blocks";
      } catch {
        pause();
        $("probeStatus").textContent = "Audio unavailable. The waveforms show the digital output.";
      }
    };
  }
}
function pause() {
  if (comparison) {
    comparison.setAttribute("aria-pressed","false");
    comparison = null;
    $("probeStatus").textContent = "";
  }
  clearInterval(timer);
  if (audio) { audio.close(); audio = null; }
  mode = "paused";
  refresh();
}
function start(next) {
  if (comparison) pause();
  mode = next;
  tickAt = performance.now();
  timer = setInterval(tick,20);
  tick();
}
async function listen() {
  if (mode === "audio") { pause(); start("silent"); return; }
  pause();
  try {
    const opened = new AudioContext();
    audio = opened;
    await opened.resume();
    if (opened !== audio) return;
    playAt = audio.currentTime + .025;
    start("audio");
  } catch {
    pause();
    feedback("Audio unavailable. Use Run silent to follow the same render.",true);
  }
}
function reset() {
  pause();
  failed = false;
  undo = pending = null;
  staged = switchFrame = 0;
  engine._restart();
  // Draw a real preview, then rewind the C++ rack before the first live edit.
  for(let i=0;i<PERIOD/BLOCK;i++) render();
  engine._restart();
  active = [source(0),source(2)];
  for(const s of slots) {
    s.menu.value = String(2*s.i+1);
    s.source.value = source(2*s.i+1);
    compile(s);
  }
  $("target").value="3";
  $("policy").value="1";
  $("boundary").value="cue";
  $("events").replaceChildren();
  log("Glass Tide + Velvet · " + hex(read(2)) + " / " + hex(read(3)));
  feedback("Two edits ready to stage. The waveform shows the original loop.");
  refresh();
}
R18Module().then(m => {
  engine = m;
  engine._restart();
  for(const s of slots) {
    s.source.oninput = () => { s.menu.value = "custom"; compile(s); };
    s.menu.onchange = () => {
      s.source.value = s.menu.value === "invalid" ? "missing_opcode\n" + source(1) : source(+s.menu.value);
      compile(s);
    };
    s.load.onclick = () => {
      s.source.value = active[s.i];
      s.menu.value = [...s.menu.options].find(o => !isNaN(+o.value) && source(+o.value) === s.source.value)?.value || "custom";
      compile(s);
    };
  }
  $("target").onchange = () => { discard(); refresh(); };
  $("stage").onclick = stage;
  $("activate").onclick = () => schedule(false);
  $("discard").onclick = discard;
  $("undo").onclick = () => schedule(true);
  $("listen").onclick = listen;
  $("run").onclick = () => mode === "paused" ? start("silent") : pause();
  $("step").onclick = () => { render(); refresh(); };
  $("restart").onclick = reset;
  window.addEventListener("resize", refresh);
  window.addEventListener("pagehide", pause);
  document.addEventListener("visibilitychange", () => { if(document.hidden) pause(); });
  showProbes();
  reset();
  main.inert = false;
}).catch(e => {
  feedback("Could not load the Studio engine. Reload the page.",true);
  console.error(e);
});
