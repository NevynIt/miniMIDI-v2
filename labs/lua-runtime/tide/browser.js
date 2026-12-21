// Adapt the existing Ensemble panel to a local, device-free Duet station.
(() => {
  const statuses = [], lines = [];
  const info = document.getElementById("info");
  let send;
  async function write(line) {
    if (!send) throw Error("Tide is still loading.");
    if (!/^[ -~]{1,767}$/.test(line)) throw Error("Invalid console line.");
    if (line === "quiet") LabSound.stop();
    send(line);
  }
  window.Ensemble = {
    status: null, send: write, lua: write,
    onLine: fn => lines.push(fn), onStatus: fn => statuses.push(fn),
  };
  async function start() {
    const m = await Tide();
    if (!m._initTide()) throw Error("Could not start the instrument.");
    send = m.cwrap("sendLine", null, ["string"]);
    const replies = m.cwrap("replies", "string", []);
    const bars = Array.from({length: 48}, () =>
      document.getElementById("viz").appendChild(document.createElement("i")));
    function block() {
      const ptr = m._renderTide() >> 2;
      if (!ptr) {
        LabSound.stop();
        info.textContent = "The event buffer filled. Tide stopped. Try a smaller chord.";
        return;
      }
      const left = m.HEAPF32.subarray(ptr, ptr + 1024);
      const right = m.HEAPF32.subarray(ptr + 1024, ptr + 2048);
      LabSound.pcm(left, right);
      let peak = 0;
      for (let i=0; i<1024; i++) peak = Math.max(peak, Math.abs(left[i]), Math.abs(right[i]));
      const bar = bars.shift();
      document.getElementById("viz").append(bar);
      bar.className = peak ? "" : "off";
      bar.style.height = Math.min(50, 5 + peak*90) + "px";
      bars.push(bar);
    }
    // The last three snippets only return data. Turn the reported heap into
    // a scale degree and give each returned patch one note in its bank.
    function diagnostics(output) {
      if (!LabSound.enabled) return;
      const scale = [50,53,55,57,60,62,65,69];
      const bytes = output.match(/^Lua (?:bytes\s+)?(\d+)/m);
      if (bytes) {
        const kb = Math.round(Number(bytes[1])/1024);
        LabSound.note(38, 64, 0.4);
        LabSound.note(scale[kb%8]+12*Math.floor(kb/8), 70, 0.5, 0.14);
      }
      for (const [,bank,names] of output.matchAll(/^([12])\t(.+, .+)$/gm)) {
        const side = bank==="1" ? 0 : 1;
        names.split(", ").slice(0,4).forEach((_,i) => {
          const index = side*4+i;
          LabSound.note(scale[index],74,0.31,index*0.12,side ? 0.6 : -0.6,!!side);
        });
      }
    }
    function status() {
      const p = m._panel();
      const state = {duet:[p&15, p>>4&15, p>>8&15, p>>12&15, m._luaHeap()]};
      window.Ensemble.status = state;
      for (const fn of statuses) fn(state);
    }
    info.textContent = "Enable sound, then play the score. Edit the roots or try a snippet. The bars show stereo peaks. Diagnostic snippets play the reported heap size or one note per patch.";
    status();
    let next = performance.now();
    setInterval(() => {
      const now = performance.now();
      if (LabSound.enabled) {
        for (let i=0; i<5 && LabSound.queued<0.08; i++) block();
        next = now + 1024/48;
      } else if (now >= next) {
        block();
        next = Math.max(now, next + 1024/48);
      }
      const output = replies().trimEnd();
      if (output) {
        diagnostics(output);
        for (const fn of lines) fn(output);
      }
    }, 8);
    setInterval(status, 125);
  }
  start().catch(e => {info.textContent = e.message;});
})();
