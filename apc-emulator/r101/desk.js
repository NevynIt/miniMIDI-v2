(async () => {
  "use strict";
  const $ = (q) => document.querySelector(q);
  const audio = ApcPreview(0.82), apc = $("apc-key-25");
  const m = await R101Player(), state = m._state;
  m._init();
  const bars = [...$("#timeline").children], lights = new Uint32Array(55);
  const keys = [...apc.shadowRoot.querySelectorAll(".key"), apc.shadowRoot.querySelector(".sustain")];
  const fingerStyle = document.createElement("style");
  fingerStyle.textContent = `
    .key[data-score],.sustain[data-score] .cap {
      outline:max(2px,.27cqw) solid #fb6550; outline-offset:-.16cqw;
      background:linear-gradient(#c0bdbd,#ffdbcc); color:#111;
    }`;
  apc.shadowRoot.append(fingerStyle);
  const choices = [...document.querySelectorAll("[data-pad]")];
  const pages = ["MIDI", "Audio", "Mixer", "Scenes", "Steps", "Play", "Voice", "Files",
    "FX", "Macros", "Edit", "32 steps", "Pages", "Name"];
  const hints = {
    0: ["Hear the four strengths", "Enable sound and choose Rehearse. Four kicks lead into a sustained Reed chord. Listen for Kit and Bass to drop out for two bars."],
    3: ["Launch a clip", "Choose a pattern in a column or use a scene button at the right. With Clip Stop selected, press below a track to stop it, then again to restart it."],
    5: ["Four strengths per sound", "Choose a kit on top. In each block of four, move from bottom left to bottom right, then top left to top right. Try the red kick first."],
    6: ["Layer the Reed", "Choose the third pad on top for Reed. Hold W and turn K1 for tone or K6 for Send X. Try the same note with Synth only."],
    11: ["Find a note", "Choose the third pad on top. Hold W. Exact D4s glow yellow and other octaves pulse. Hold a step and play a key to edit it."],
    12: ["Choose a page", "Try the sixth pad across the top for drums. The fourth pad on row two opens the 32-step editor."],
  };
  function put(selector, value) {
    const node = $(selector);
    if (node.textContent !== value) node.textContent = value;
  }
  function paint() {
    apc.setKeyLights(new Uint8Array(m.HEAP16.buffer, m._keyLights(0), 73));
    const playing = state(0), panic = state(1), show = state(2), cursor = state(3), page = state(6);
    const bar = Math.min(7, Math.floor(cursor / 96000));
    const guide = panic ? ["Panic is latched", "Press Play to restart. Stop before choosing Rehearse again."]
      : show ? [
        ["Four kick strengths", "Listen for the four strikes getting stronger. K8 is the master volume."],
        ["Hold the chord", "The Reed plays D, F and A. Sustain keeps them ringing after the keys lift."],
        ["Hands off", "The band continues. Watch the two leftmost track buttons."],
        ["Cue the break", "Kit and Bass queue their stops halfway through this bar."],
        ["Two bars of space", "Kit and Bass have stopped. Listen to the Reed without the rhythm section."],
        ["Cue the return", "Both clips are queued again. The band will return together."],
        ["Back on the beat", "Bass and drums return at frame 576,000."],
        ["Last bar", "The rehearsal stops by itself. Switch the instrument to compare attacks."],
      ][bar] : hints[page] || ["Explore the panel", "Tap Shift alone to switch pages. Hold Shift with a printed mode to change the bottom buttons."];
    put("#stage", guide[0]);
    put("#guide", guide[1]);
    put("#message", show || panic ? "" : m.UTF8ToString(m._description()));
    put("#view", pages[page]);
    put("#bpm", state(7) + " BPM");
    put("#position", panic ? "Panic" : show ? "Bar " + (bar + 1) + " of 8" :
      state(9) ? "Recording" : playing ? "Step " + (state(14) + 1) : "Stopped");
    put("#master", "Main " + state(5));
    put("#hits", state(8) ? state(4) + " flash hits" : "Synth only");
    put("#play", playing && !show ? "Pause" : "Play");
    $("#meter").style.setProperty("--fill", Math.min(100, 100 * Math.sqrt(state(15) / 32767)) + "%");
    $("#play").disabled = !!show;
    $("#show").disabled = !!(playing || panic);
    $("#bank").disabled = !!(playing || panic);
    $("#stop").disabled = $("#panic").disabled = false;
    for (const [i, b] of bars.entries()) {
      b.classList.toggle("here", !!show && bar === i);
      b.classList.toggle("played", !!show && i < bar);
    }
    for (const b of choices) {
      b.disabled = !!(show || panic);
      b.setAttribute("aria-pressed", page === (4 - (b.dataset.pad >> 3)) * 8 + b.dataset.pad % 8);
    }
    const fingers = m._fingers(48 + apc.octave * 12);
    keys.forEach((key, i) => key.toggleAttribute("data-score", !!(fingers & (1 << i))));
    for (let i = 0; i < lights.length; ++i) {
      const v = m._lamp(i);
      if (v !== lights[i]) {
        apc.receive(apc.ports.feedback, [v >> 16, (v >> 8) & 255, v & 255]);
        lights[i] = v;
      }
    }
  }
  const focus = () => apc.focus({ preventScroll: true });
  function send(cable, s, n, v) {
    m._input(cable, s, n, v);
    if (cable === 1 && n === 81) audio.clear();
  }
  function tap(n) { send(1, 144, n, 127); send(1, 128, n, 0); }
  apc.addEventListener("midioutput", ({ detail }) => { send(detail.cable, ...detail.bytes); paint(); });
  for (const [id, n] of [["#play", 91], ["#stop", 81]]) $(id).onclick = () => { tap(n); paint(); focus(); };
  $("#panic").onclick = () => {
    send(1, 144, 98, 127); tap(81); send(1, 128, 98, 0);
    audio.clear(); paint(); focus();
  };
  $("#show").onclick = () => { audio.clear(); m._show(); paint(); focus(); };
  $("#bank").onchange = (e) => { audio.clear(); m._bank(Number(e.target.value)); paint(); };
  for (const b of choices) b.onclick = () => {
    if (state(6) !== 12) tap(98);
    tap(Number(b.dataset.pad)); paint(); focus();
  };
  $("#focus").onclick = focus;
  for (const e of ["focusin", "focusout"]) apc.addEventListener(e, () => {
    put("#focus", e === "focusin" ? "Keyboard active" : "Enable keyboard");
    $("#focus").classList.toggle("active", e === "focusin");
  });
  const reset = () => { apc.releaseAll(); m._disconnect(); audio.clear(); paint(); };
  window.addEventListener("blur", reset);
  document.addEventListener("visibilitychange", () => { if (document.hidden) reset(); });
  const pump = audio.stream((n) => {
    const ptr = m._render(n) / 2;
    return m.HEAP16.subarray(ptr, ptr + n * 128);
  });
  paint();
  setInterval(pump, 8);
  setInterval(paint, 50);
})().catch(() => { document.querySelector("#position").textContent = "Could not load the player. Reload to retry."; });
