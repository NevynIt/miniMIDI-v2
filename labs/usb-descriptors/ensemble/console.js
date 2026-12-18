"use strict";
window.Ensemble = (() => {
  const $ = (id) => document.getElementById(id);
  const subscribers = { status: [], page: [], line: [] };
  const notify = (type, value) => {
    for (const fn of subscribers[type])
      try {
        fn(value);
      } catch (e) {
        console.error(e);
      }
  };
  let current = null,
    active = "home",
    session = null,
    notice,
    compiler;
  function report(message) {
    clearTimeout(notice);
    $("notice").textContent = message;
    $("notice").hidden = false;
    notice = setTimeout(() => ($("notice").hidden = true), 4500);
  }
  function openPage() {
    const hash = location.hash.slice(1);
    const target = ["synth", "patchbay", "sequencer", "lua", "home"].includes(hash) ? hash : "PAGE_DEFAULT";
    active = target;
    document.querySelectorAll("body>.view").forEach((v) => (v.hidden = v.id !== target));
    document
      .querySelectorAll("#deck nav a")
      .forEach((a) => a.toggleAttribute("aria-current", a.hash === "#" + target));
    window.scrollTo(0, 0);
    notify("page", target);
  }
  window.addEventListener("hashchange", openPage);
  function show(s) {
    const prev = current;
    current = s;
    $("linkState").textContent = s
      ? s.engine[1]
        ? "● Pico · " + s.mhz + " MHz · " + (s.seq[1] ? "Playing" : "Connected")
        : "Engine unavailable"
      : "Open in Chrome or Edge · USB device";
    $("plug").textContent = s ? "Disconnect" : "Connect Pico";
    for (const b of document.querySelectorAll("#home button,#panic")) b.disabled = !s;
    for (let i = 0; i < 2; i++) {
      const a = s?.["core" + i],
        b = prev?.["core" + i];
      const load =
        a && b && a[1] > b[1] && a[0] >= b[0] ? Math.min(100, (100 * (a[0] - b[0])) / (a[1] - b[1])) : null;
      $("m" + i).value = load || 0;
      $("u" + i).textContent = load == null ? "–" : Math.round(load) + "%";
    }
    $("xruns").textContent = s
      ? s.miss + " missed · " + (s.over + s.under) + " buffer errors"
      : "48 kHz · Fixed16";
    $("timing").textContent = s
      ? "Worst block " +
        s.maxBlockUs +
        " / 1333 µs · " +
        s.drops +
        " USB MIDI drops · " +
        s.seq[12] +
        " sequencer overflows · " +
        s.seq[13] +
        " routing errors · " +
        s.engine[3] +
        " audio faults"
      : "";
    $("songState").textContent = s
      ? s.seq[1]
        ? "Bar " + (1 + (s.seq[3] >> 4)) + " · " + s.seq[2] + " BPM"
        : "Ready on Pico"
      : "Connect Pico → Listen → Play";
    for (const b of document.querySelectorAll("[data-scene]"))
      b.setAttribute("aria-pressed", !!s && s.seq[7] === +b.dataset.scene);
    notify("status", s);
  }
  function enqueue(fn) {
    const c = session;
    if (!c || c.closing) return Promise.reject(Error("Connect Pico first"));
    const p = c.queue.then(() => {
      if (c !== session || c.closing) throw Error("Disconnected");
      return fn(c);
    });
    c.queue = p.catch(() => {});
    return p;
  }
  async function request(c, line, raw = false) {
    if (c.closing || session !== c) throw Error("USB disconnected");
    if (!/^[ -~]{1,767}$/.test(line) || (!raw && line.length > 766))
      throw Error("Invalid command length or characters");
    const bytes = new TextEncoder().encode((raw ? "" : "@") + line + "\n");
    if (raw) return c.writer.write(bytes);
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        c.pending = null;
        reject(Error("No Pico reply · " + line.split(" ")[0]));
        disconnect(c);
      }, 2200);
      c.pending = (answer) => {
        c.pending = null;
        clearTimeout(timer);
        if (answer === null) return reject(Error("USB disconnected"));
        if (answer === "OK") return resolve(answer);
        if (answer === "ERR") return reject(Error("Pico rejected " + line.split(" ")[0]));
        try {
          resolve(JSON.parse(answer));
        } catch {
          reject(Error("Invalid Pico reply"));
        }
      };
      c.writer.write(bytes).catch(() => c.pending?.(null));
    });
  }
  async function read(c) {
    let text = "";
    const decode = new TextDecoder();
    try {
      while (!c.closing) {
        const { done, value } = await c.reader.read();
        if (done) break;
        text += decode.decode(value, { stream: true });
        const lines = text.split("\n");
        text = lines.pop().slice(-8000);
        for (let line of lines) {
          line = line.replace(/\r$/, "");
          if (line.startsWith("\x1e") && c.pending) c.pending(line.slice(1));
          else if (line) notify("line", line);
        }
      }
    } catch (e) {
      if (!c.closing) report(e.message);
    } finally {
      if (!c.closing) disconnect(c);
    }
  }
  async function disconnect(c) {
    if (!c || c.closing) return;
    c.closing = true;
    clearInterval(c.timer);
    c.pending?.(null);
    if (c === session) {
      session = null;
      show(null);
      stopAudio();
    }
    try {
      await c.reader.cancel();
    } catch {}
    try {
      await c.writer.close();
    } catch {}
    c.reader.releaseLock();
    c.writer.releaseLock();
    try {
      await c.port.close();
    } catch {}
  }
  const send = (line) => enqueue((c) => request(c, line));
  const lua = (line) => enqueue((c) => request(c, line, true));
  async function poll(c) {
    if (c.polling || c.closing) return;
    c.polling = true;
    try {
      const s = await send("status");
      if (!s.seq || !s.images || !s.engine[1]) throw Error("Select the Pico running Ensemble");
      if (session === c) show(s);
    } catch (e) {
      report(e.message);
      await disconnect(c);
    } finally {
      c.polling = false;
    }
  }
  async function connect() {
    if (session) return disconnect(session);
    $("plug").disabled = true;
    let port;
    try {
      port = await navigator.serial.requestPort({
        filters: [{ usbVendorId: 0xcafe, usbProductId: 0x4052 }],
      });
      await port.open({ baudRate: 115200 });
      await port.setSignals({ dataTerminalReady: true });
      const c = (session = {
        port,
        reader: port.readable.getReader(),
        writer: port.writable.getWriter(),
        queue: Promise.resolve(),
      });
      read(c);
      await poll(c);
      if (!c.closing) {
        c.timer = setInterval(() => poll(c), 250);
        // Connecting while the sequencer is running must preserve the take.
        if (!current.engine[0]) await send("engine 1");
      }
    } catch (e) {
      report(e.message);
      if (session?.port === port && session) await disconnect(session);
      else
        try {
          await port?.close();
        } catch {}
    } finally {
      $("plug").disabled = false;
    }
  }
  async function compile(source) {
    if (!compiler) {
      const packed = Uint8Array.from(atob(fixedCompiler), (c) => c.charCodeAt(0));
      const data = await new Response(
        new Blob([packed]).stream().pipeThrough(new DecompressionStream("gzip")),
      ).arrayBuffer();
      compiler = new Assembler(await WebAssembly.compile(data));
    }
    return compiler.build(source, 48000).binary;
  }
  async function upload(slot, data) {
    if (
      ![1, 2, 3].includes(slot) ||
      !(data instanceof Uint8Array) ||
      data.length > 2048 ||
      data.length < 12
    )
      throw Error("Expected a Fixed16 program up to 2048 bytes");
    const bytes = data.slice();
    return enqueue(async (c) => {
      await request(c, "upload " + slot + " " + bytes.length);
      for (let pos = 0; pos < bytes.length; pos += 192) {
        const hex = Array.from(bytes.slice(pos, pos + 192), (n) => n.toString(16).padStart(2, "0")).join(
          "",
        );
        await request(c, "chunk " + pos + " " + hex);
      }
      await request(c, "install");
      const s = await request(c, "status");
      if (s.images[slot - 1] !== new DataView(bytes.buffer).getUint32(bytes.length - 4, true))
        throw Error("Pico image checksum mismatch");
      show(s);
      return s.images[slot - 1];
    });
  }
  // The only Web Audio source is captured USB audio. Never monitor back to the Pico.
  let context, stream, levelTimer;
  function stopAudio() {
    clearInterval(levelTimer);
    stream?.getTracks().forEach((t) => t.stop());
    context?.close();
    context = stream = null;
    $("monitor").hidden = true;
    $("listen").textContent = "Listen";
  }
  async function listen() {
    if (context) return stopAudio();
    try {
      context = new AudioContext();
      await context.resume();
      const consent = await navigator.mediaDevices.getUserMedia({ audio: true });
      consent.getTracks().forEach((t) => t.stop());
      const list = (await navigator.mediaDevices.enumerateDevices()).filter(
        (d) => d.deviceId && !["default", "communications"].includes(d.deviceId),
      );
      const isUsb = (d) => /minimidi|cafe:4052/i.test(d.label);
      const sources = list.filter((d) => d.kind === "audioinput");
      const inputs = sources.filter(isUsb);
      const sinks = list.filter((d) => d.kind === "audiooutput" && !isUsb(d));
      // Some drivers expose the Pico as a generic line input. Never
      // automatically start a microphone with an unknown device label.
      const manual = inputs.length === 0;
      if (manual) inputs.push(...sources);
      for (const [id, devices, name] of [
        ["capture", inputs, "Pico input"],
        ["speaker", sinks, "Headphones"],
      ]) {
        const el = $(id);
        el.replaceChildren(new Option(name, ""), ...devices.map((d) => new Option(d.label, d.deviceId)));
        if (devices.length === 1 && !manual) el.selectedIndex = 1;
      }
      $("monitor").hidden = false;
      $("listen").textContent = "Mute monitor";
      if (!context.setSinkId) throw Error("Use a DAW or a browser with audio output selection");
      if (!inputs.length) throw Error("No miniMIDI capture found. Check browser microphone permission.");
      if (!sinks.length) throw Error("Connect separate headphones or speakers first");
      if (manual) report("Choose the Pico line input and separate headphones");
      await monitor();
    } catch (e) {
      stopAudio();
      report(e.message);
    }
  }
  async function monitor() {
    clearInterval(levelTimer);
    stream?.getTracks().forEach((t) => t.stop());
    const id = $("capture").value,
      out = $("speaker").value;
    if (!id || !out) {
      $("audible").textContent = "Choose input and output";
      return;
    }
    const devices = await navigator.mediaDevices.enumerateDevices();
    const src = devices.find((d) => d.deviceId === id),
      dest = devices.find((d) => d.deviceId === out);
    if (!src || !dest || (src.groupId && src.groupId === dest.groupId))
      throw Error("Choose headphones or speakers separate from the Pico");
    await context.setSinkId(out);
    stream = await navigator.mediaDevices.getUserMedia({
      audio: {
        deviceId: { exact: id },
        channelCount: 2,
        echoCancellation: false,
        autoGainControl: false,
        noiseSuppression: false,
      },
    });
    const source = context.createMediaStreamSource(stream),
      meter = context.createAnalyser(),
      gain = context.createGain();
    gain.gain.value = 0.5;
    source.connect(meter).connect(gain).connect(context.destination);
    const data = new Float32Array(meter.fftSize);
    levelTimer = setInterval(() => {
      meter.getFloatTimeDomainData(data);
      let peak = 0;
      for (const x of data) peak = Math.max(peak, Math.abs(x));
      $("signal").value = Math.sqrt(peak);
      $("audible").textContent = peak > 0.00025 ? "Pico signal" : "Listening";
    }, 130);
  }
  for (const name of ["capture", "speaker"])
    $(name).onchange = () =>
      monitor().catch((e) => {
        stopAudio();
        report(e.message);
      });
  $("plug").onclick = connect;
  if (!navigator.serial) {
    $("plug").disabled = true;
    $("linkState").textContent = "Web Serial requires desktop Chrome or Edge";
  }
  $("listen").onclick = listen;
  const guard = (fn) => () => fn().catch((e) => report(e.message));
  $("panic").onclick = guard(() => send("quiet"));
  $("newTake").onclick = guard(() => send("clear"));
  for (const b of document.querySelectorAll("[data-scene]"))
    b.onclick = guard(() => send("scene " + b.dataset.scene));
  $("goShow").onclick = guard(async () => {
    for (const cmd of [
      "quiet",
      "normal",
      "song 1",
      "audio 0 1",
      "audio 1 2",
      "audio 2 3",
      "audio 3 3",
      "audio 4 3",
      "audio 5 3",
      "program 1 0",
      "program 2 1",
      "cc 1 7 84",
      "cc 2 7 78",
      "fx 2 60 1",
      "clear",
      "start",
    ])
      await send(cmd);
    await lua(
      "eval for i=1,48 do mm.dsp.cc(1,74,22+math.abs(8-i%16)*10) mm.sleep(268) end print('First Light')",
    );
  });
  const svg = $("rings");
  for (let i = 0; i < 26; i++) {
    const path = document.createElementNS(svg.namespaceURI, "path");
    path.setAttribute(
      "d",
      "M -30 " +
        (302 + i * 6) +
        " Q 95 " +
        (330 - i * 6) +
        " 155 " +
        (179 - i * 4) +
        " T 300 " +
        (195 + i * 5) +
        " T 560 " +
        (36 + i * 4),
    );
    path.setAttribute("stroke", ["#c9fa79", "#a7d6ef", "#ffbf91"][Math.floor(i / 9)]);
    path.setAttribute("opacity", 0.95 - (i % 9) * 0.055);
    svg.append(path);
  }
  return {
    send,
    lua,
    report,
    compile,
    upload,
    openPage,
    get active() {
      return active;
    },
    get status() {
      return current;
    },
    onLine: (f) => subscribers.line.push(f),
    onStatus: (f) => subscribers.status.push(f),
    onPage: (f) => subscribers.page.push(f),
  };
})();
