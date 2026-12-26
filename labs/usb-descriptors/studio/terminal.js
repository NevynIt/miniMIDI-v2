// Plain CDC and unfamiliar serial devices do not speak the @/RS Studio protocol.
window.openMidiTerminal = async function (port) {
  window.mmSound?.stop();
  const info = port.getInfo?.();
  const live = info?.usbVendorId === 0xf00d && info.usbProductId === 0x0180;
  const box = document.createElement("dialog");
  box.setAttribute("aria-label", "Serial terminal");
  box.style.cssText = "width:min(38rem,90vw);border:1px solid #576975;border-radius:16px;background:#10212c;color:#f1faf9;padding:20px;box-shadow:0 12px 60px #0007";
  box.innerHTML = `<strong>Serial terminal</strong> · 115200 baud · LF
    <p style="font-size:.9rem">Only send commands your device understands. For Crossing Live, try <code>scan</code> or enter <code>lua</code>. Type <code>exit</code> to leave Lua.</p>
    <pre role="log" aria-live="polite" style="background:#07141b;color:#b8f5dd;padding:12px;white-space:pre-wrap;overflow-wrap:anywhere;overflow:auto;height:32vh"></pre>
    <form style="display:flex;gap:8px"><input aria-label="Serial command" maxlength="239" autocomplete="off" spellcheck="false" style="min-width:0;flex:1;background:white;color:black;padding:8px"><button type="submit">Send</button></form>
    <div style="display:flex;gap:8px;flex-wrap:wrap;margin-top:12px"><button type="button">Disconnect</button></div>`;
  if (live) {
    box.querySelector("strong").textContent = "Pico hardware · USB serial";
    box.querySelector("p").textContent = "The Pico generates the sound. This panel only sends commands. Use enable if muted. Exit Lua before using the buttons.";
  }
  const log = box.querySelector("pre"), input = box.querySelector("input");
  const controls = box.querySelector("div");
  let reader, writer, closing = false;
  function show(text) {
    log.textContent = (log.textContent + text).slice(-12000);
    log.scrollTop = log.scrollHeight;
  }
  let releaseTimer;
  function release() {
    if (!releaseTimer) return;
    clearTimeout(releaseTimer);
    releaseTimer = null;
    return send("lua return note(1,60,0)");
  }
  async function close() {
    if (closing) return;
    const pending = release();
    closing = true;
    await pending;
    try { await reader?.cancel(); } catch {}
    try { reader?.releaseLock(); } catch {}
    try { writer?.releaseLock(); } catch {}
    try { await port.close(); } catch {}
    box.close();
    box.remove();
  }
  try {
    await port.open({ baudRate: 115200, bufferSize: 16384 });
    if (port.setSignals) await port.setSignals({dataTerminalReady:true}).catch(()=>{});
    reader = port.readable.getReader();
    writer = port.writable.getWriter();
  } catch (e) { await close(); throw e; }
  async function send(line) {
    if (!line || closing) return;
    show(line+"\n");
    try { await writer.write(new TextEncoder().encode(line+"\n")); }
    catch (e) { show(e.message+"\n"); }
    input.focus();
  }
  controls.querySelector("button").onclick = close;
  if (live) {
    const test = document.createElement("button");
    test.textContent = "Test C4 on Pico";
    test.onclick = () => {
      if (releaseTimer) return;
      send("lua return note(1,60,55)");
      releaseTimer = setTimeout(release, 300);
    };
    controls.prepend(test);
  }
  for (const command of [...(live ? ["state","enable","mute","resume"] : []),"id","scan","audio","bridge","bridge on","bridge off","lua","exit","panic"]) {
    const button = document.createElement("button");
    button.type = "button";
    button.textContent = command;
    button.onclick = () => { release(); send(command); };
    controls.append(button);
  }
  box.oncancel = (e) => { e.preventDefault(); close(); };
  box.querySelector("form").onsubmit = (e) => {e.preventDefault();release();send(input.value);input.value="";};
  document.body.append(box);
  box.showModal();
  if (live) { await send("id"); await send("state"); }
  input.focus();
  const decode = new TextDecoder();
  (async () => {
    try {
      while (!closing) {
        const {done,value} = await reader.read();
        if (done) break;
        show(decode.decode(value,{stream:true}));
      }
    } catch (e) { if (!closing) show(e.message+"\n"); }
    if (!closing) { show("\nDevice disconnected. Close this terminal to reconnect."); input.disabled = true; }
  })();
};
