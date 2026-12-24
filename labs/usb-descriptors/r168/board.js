// The R165 and R166 native consoles use plain CRLF, unlike Studio's @/RS
// framing. Keep this explicit connection independent of the Studio session.
function crossingBoard($, slot, program) {
  let port,
    reader,
    writer,
    bytes = new Uint8Array(),
    kind,
    active;
  const output = (s) => ($("board-log").textContent = s);
  async function close() {
    kind = null;
    $("board-controls").hidden = true;
    $("board").textContent = "Choose board";
    try {
      await reader?.cancel();
    } catch {}
    reader?.releaseLock();
    writer?.releaseLock();
    reader = writer = null;
    try {
      await port?.close();
    } catch {}
    port = null;
    bytes = new Uint8Array();
  }
  async function receive() {
    let timer;
    try {
      const data = await Promise.race([
        reader.read(),
        new Promise((_, reject) => {
          timer = setTimeout(() => reject(Error("Board reply timed out")), 3000);
        }),
      ]);
      if (data.done) throw Error("Board disconnected");
      const buf = new Uint8Array(bytes.length + data.value.length);
      buf.set(bytes);
      buf.set(data.value, bytes.length);
      bytes = buf;
    } finally {
      clearTimeout(timer);
    }
  }
  async function line(command) {
    if (command) await writer.write(new TextEncoder().encode(command + "\n"));
    while (bytes.indexOf(10) < 0) {
      if (bytes.length > 512) throw Error("Expected a board reply");
      await receive();
    }
    const n = bytes.indexOf(10),
      reply = new TextDecoder().decode(bytes.subarray(0, n)).trim();
    bytes = bytes.subarray(n + 1);
    return reply;
  }
  async function take(n) {
    while (bytes.length < n) await receive();
    const part = bytes.subarray(0, n);
    bytes = bytes.subarray(n);
    return part;
  }
  async function export166() {
    const reply = await line("save");
    if (reply !== "MM166") throw Error(reply);
    const file = new Uint8Array(600000);
    let next = 1024,
      header = false;
    for (;;) {
      const pair = await take(8),
        view = new DataView(pair.buffer, pair.byteOffset, 8);
      const pos = view.getUint32(0, true),
        n = view.getUint32(4, true);
      if (!n) {
        if (!header || pos !== next || (await line()) !== "saved") throw Error("Incomplete export");
        return file.slice(0, next);
      }
      if (header || pos + n > file.length) throw Error("Invalid export");
      if (!pos && n === 1024) header = true;
      else if (pos === next && n <= 512) next += n;
      else throw Error("Bad export offset");
      file.set(await take(n), pos);
    }
  }
  async function export165() {
    // Read the active saved slot, never issue flash/boot commands.
    const file = new Uint8Array(600000);
    let next = 0,
      end = 48;
    while (next < end) {
      const hex = await line("get " + active + " " + next);
      if (!/^(?:[0-9a-f]{2}){1,48}$/i.test(hex)) throw Error("Slot read failed");
      file.set(
        Uint8Array.from(hex.match(/../g), (h) => parseInt(h, 16)),
        next,
      );
      if (!next) end = new DataView(file.buffer).getUint32(4, true);
      next += hex.length / 2;
      if (end > file.length || end < 1024 || next > end) throw Error("Invalid slot length");
      if (!(next % 4800)) output("Reading slot " + active + " · " + Math.floor((next * 100) / end) + "%");
    }
    return file.slice(0, next);
  }
  function bind(id, fn) {
    $(id).onclick = async () => {
      const buttons = document.querySelectorAll("#x-board-box button");
      for (const b of buttons) b.disabled = true;
      try {
        await fn();
      } catch (e) {
        output(e.message);
        await close();
      } finally {
        for (const b of buttons) b.disabled = false;
      }
    };
  }
  const terminal = document.createElement("button");
  terminal.textContent = "Serial terminal";
  terminal.type = "button";
  $("board").after(terminal);
  terminal.onclick = async () => {
    try {
      if (port) throw Error("Disconnect the board remote first");
      if (!navigator.serial) throw Error("Use Chrome or Edge with Web Serial");
      await window.openMidiTerminal(await navigator.serial.requestPort());
    } catch(e) { output(e.message); }
  };
  bind("board", async () => {
    if (port) {
      await close();
      output("Disconnected");
      return;
    }
    if (!navigator.serial) throw Error("Use Chrome or Edge with Web Serial");
    port = await navigator.serial.requestPort();
    const info = port.getInfo?.();
    if (info && info.usbVendorId !== 0xf00d && info.usbVendorId !== 0xcafe) {
      const other = port;
      port = null;
      await window.openMidiTerminal(other);
      return;
    }
    await port.open({ baudRate: 115200, bufferSize: 16384 });
    await port.setSignals({ dataTerminalReady: true });
    reader = port.readable.getReader();
    writer = port.writable.getWriter();
    const id = await line("id");
    if (/^R165 active=[012] /.test(id)) {
      kind = 165;
      active = +id.match(/active=(\d)/)[1];
    } else if (/^[\w -]+ [0-9a-f]{16} (?:Crossing v1|Live 1\.5 UAC2 MIDI Lua|Native Lua \/ PIO host|Crossing Keys Lua)$/i.test(id)) kind = 166;
    else throw Error("Expected a Crossing board. Use Connect Pico for Studio firmware.");
    $("board").textContent = "Disconnect board";
    $("board-controls").hidden = false;
    $("board-read").textContent = kind === 166 ? "Download idle project" : "Download saved slot " + active;
    output(kind === 165 ? id : await line("state"));
  });
  const commands = {
    status: () => (kind === 165 ? "id" : "state"),
    play: () => "play",
    stop: () => "stop",
    patch: () => [kind === 165 ? "program" : "patch", slot(), program(), 0].join(" "),
    panic: () => "panic",
    resume: () => "resume",
    enable: () => (kind === 165 ? "on" : "enable"),
    mute: () => (kind === 165 ? "off" : "mute"),
  };
  for (const [name, command] of Object.entries(commands))
    bind("board-" + name, async () => {
      const s = command();
      output(s + " · " + (await line(s)));
    });
  bind("board-read", async () => {
    const file = kind === 165 ? await export165() : await export166();
    const check = crossingEndpoint(JSON.parse(document.getElementById("x1-assets").textContent));
    check.dispatch(["begin", file.length]);
    for (let i = 0; i < file.length; i += 510)
      check.dispatch(["write", i, btoa(String.fromCharCode(...file.subarray(i, i + 510)))]);
    const opened = check.dispatch(["open"]);
    if (opened.error) throw Error(opened.error);
    const link = document.createElement("a");
    link.download = "R" + kind + "-g" + opened.gen + ".mmp";
    link.href = URL.createObjectURL(new Blob([file]));
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 30000);
    output("Checked " + file.length + " bytes · Open the downloaded .mmp to edit");
  });
}
