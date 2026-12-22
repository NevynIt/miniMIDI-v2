"use strict";
const sound = ApcPreview();
const statusLine = document.querySelector("#transport");
SharedBand().then(m => {
  const pages = ["MIDI", "Audio", "Mixer", "Scenes", "Steps", "Play pads", "Voice",
    "Files", "FX", "Macros", "Edit", "32 steps", "Pages", "Name"];
  const units = ["A", "B"].map((id, i) => {
    const section = document.querySelector("template").content.firstElementChild.cloneNode(true);
    document.querySelector("main").append(section);
    const heading = section.querySelector("h2"), select = section.querySelector("select");
    const keys = section.querySelector("apc-key-25"), button = section.querySelector("button");
    const message = section.querySelector("p");
    keys.ports = { keybed: id+"-keys", panel: id+"-panel", feedback: id+"-feedback" };
    keys.setAttribute("aria-label", "APC "+id);
    select.setAttribute("aria-label", "Page "+id);
    button.setAttribute("aria-label", "Disconnect "+id);
    pages.forEach((name, n) => {
      const o = new Option(name, String(n));
      o.disabled = n === 13;
      select.add(o);
    });
    let old;
    function tap(n) {
      m._midi(i, 1, 144, n, 127);
      m._midi(i, 1, 128, n, 0);
    }
    function page(n) {
      if (m._page(i) !== 12) tap(98);
      if (n < 12) tap((4 - Math.floor(n / 8)) * 8 + n % 8);
    }
    page(i ? 5 : 3);
    select.onchange = () => { page(Number(select.value)); draw(); };
    keys.addEventListener("midioutput", ({detail}) => {
      m._midi(i, detail.cable, ...detail.bytes);
      draw();
    });
    button.onmousedown = e => e.preventDefault();
    button.onclick = () => {
      const on = keys.inert;
      m._attach(i, Number(on));
      keys.inert = select.disabled = !on;
      if (!on) { keys.releaseAll(); keys.clearLeds(); keys.setKeyLights(null); }
      old = undefined;
      button.textContent = on ? "Disconnect" : "Reconnect";
      button.setAttribute("aria-label", button.textContent+" "+id);
      draw();
    };
    return { i, keys, tap, paint() {
      const ptr = m._lights(i);
      if (ptr) {
        const data = m.HEAPU8.subarray(ptr, ptr+293);
        for (let k=0; k<220; k+=4)
          if (!old || data[k+1] !== old[k+1] || data[k+3] !== old[k+3])
            keys.receive(keys.ports.feedback, data.subarray(k+1,k+4));
        keys.setKeyLights(data.subarray(220));
        old = data.slice(0,220);
        select.value = String(m._page(i));
      }
      const part = ptr ? m.UTF8ToString(m._part(i)) + (m._page(i) === 4 ? " · Beat "+(1+m._beat(i)) : "") : "Offline";
      const text = ptr ? m.UTF8ToString(m._message(i)) : "Reconnect to follow the band.";
      if (heading.textContent !== id+" · "+part) heading.textContent = id+" · "+part;
      if (message.textContent !== text) message.textContent = text;
    }};
  });
  const play = document.querySelector("#play"), meter = document.querySelector("meter");
  const controls = [play, document.querySelector("#stop"), document.querySelector("#panic")];
  function draw() {
    const state = m._state();
    sound.panic(state === 3);
    units.forEach(u => u.paint());
    const text = ["Stopped","Playing","Recording","Panic"][state]+" · Main "+m._level();
    if (statusLine.textContent !== text) statusLine.textContent = text;
    play.textContent = state===1 || state===2 ? "Pause" : "Play";
    controls.forEach(b => b.disabled = units.every(u => u.keys.inert));
  }
  controls.forEach((button,j) => button.onclick = () => {
    const u = units.find(u => !u.keys.inert);
    if (!u) return;
    if (j===2) m._midi(u.i,1,144,98,127);
    u.tap(j ? 81 : 91);
    if (j===2) m._midi(u.i,1,128,98,0);
    draw();
  });
  let peak=0;
  const stream = sound.stream(blocks => {
    const at = m._render(blocks)/2;
    const pcm = m.HEAP16.subarray(at,at+128*blocks);
    for (const x of pcm) peak = Math.max(peak,Math.abs(x));
    return pcm;
  });
  draw();
  setInterval(stream,10);
  setInterval(() => { meter.value=peak; peak=0; draw(); },50);
}).catch(error => { statusLine.textContent = error.message; });
