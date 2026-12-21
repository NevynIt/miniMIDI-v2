(() => {
  const $ = (id) => document.getElementById(id);
  let port,
    reader,
    writer,
    timer,
    stream,
    context,
    raf,
    chain = Promise.resolve();
  const statuses = [],
    lines = [];
  function report(msg) {
    $("info").textContent = msg;
  }
  function status(s) {
    window.Ensemble.status = s;
    for (const fn of statuses) fn(s);
  }
  function write(s) {
    const dest = writer;
    const next = chain.then(async () => {
      if (!dest || writer !== dest) throw Error("Connect Pico first");
      if (!/^[ -~]{1,767}$/.test(s)) throw Error("Invalid serial line");
      await dest.write(new TextEncoder().encode(s + "\n"));
    });
    chain = next.catch(() => {});
    return next;
  }
  window.Ensemble = {
    status: null,
    send: write,
    lua: write,
    onLine: (f) => lines.push(f),
    onStatus: (f) => statuses.push(f),
  };
  function parse(line) {
    if (line.startsWith("{")) {
      try {
        const s = JSON.parse(line);
        if (Array.isArray(s.duet) && s.engine) {
          status(s);
          return;
        }
      } catch {}
    }
    if (line) for (const fn of lines) fn(line);
  }
  async function connect() {
    $("plug").disabled = true;
    try {
      if (reader) {
        await reader.cancel();
        return;
      }
      if (!navigator.serial) throw Error("Use desktop Chrome or Edge for Web Serial.");
      port = await navigator.serial.requestPort({
        filters: [{ usbVendorId: 0xcafe, usbProductId: 0x4052 }],
      });
      await port.open({ baudRate: 115200 });
      reader = port.readable.getReader();
      writer = port.writable.getWriter();
      $("plug").textContent = "Disconnect";
      $("plug").disabled = false;
      report("Connected. Choose audio or monitor the stereo USB return in your DAW.");
      let busy = false;
      const poll = async () => {
        if (busy) return;
        busy = true;
        try {
          await write("status");
        } catch (e) {
          report(e.message);
        } finally {
          busy = false;
        }
      };
      timer = setInterval(poll, 300);
      poll();
      const dec = new TextDecoder();
      let rest = "";
      try {
        while (true) {
          const { value, done } = await reader.read();
          if (done) break;
          const batch = (rest + dec.decode(value, { stream: true })).split(/\r?\n/);
          rest = batch.pop().slice(-4096);
          batch.forEach(parse);
        }
      } finally {
        clearInterval(timer);
        status(null);
        $("plug").disabled = true;
        reader.releaseLock();
        reader = null;
        writer.releaseLock();
        writer = null;
        await port.close().catch(() => {});
        port = null;
        $("plug").textContent = "Connect Pico";
        report("Serial disconnected.");
      }
    } catch (e) {
      report(e.message);
    } finally {
      $("plug").disabled = false;
    }
  }
  $("plug").onclick = connect;
  const bars = Array.from({ length: 48 }, () => $("viz").appendChild(document.createElement("i")));
  function draw(data) {
    bars.forEach((b, i) => {
      const v = data ? data[i] : 0;
      b.className = v ? "" : "off";
      b.style.height = 5 + v * 0.16 + "px";
    });
  }
  draw();
  // This small disk page previews the shipped score without Web Serial or capture.
  $("sample").onclick = () => {
    if (!LabSound.enabled) return report("Choose Enable sound first.");
    stop();
    LabSound.stop();
    const { roots, tune, step } = /*score*/{};
    let at = 0;
    for (const [i, root] of roots.entries()) {
      if (!(i % 2)) at += 0.024;
      const third = root === 50 ? 3 : 4;
      LabSound.note(root-12, 80, 8*step, at, -0.3);
      LabSound.note(root+third, 59, 8*step, at, -0.3);
      for (const [j, k] of tune.entries()) {
        LabSound.note(root+12+(k ?? third), j%4 ? 72 : 98, step-0.04, at, 0.3, true);
        at += step;
      }
    }
    report("Original Tide · eight bars with browser instruments. Connect Pico to perform edits.");
  };
  window.addEventListener("soundmute", stop);
  document.addEventListener("click", event => {
    if (event.target.closest('[data-t="stop"]')) LabSound.stop();
  });
  let generation = 0;
  function stop() {
    generation++;
    cancelAnimationFrame(raf);
    draw();
    stream?.getTracks().forEach((t) => t.stop());
    stream = null;
    context?.close();
    context = null;
    $("monitor").textContent = "Monitor";
  }
  $("devices").onclick = async () => {
    try {
      const permission = await navigator.mediaDevices.getUserMedia({ audio: true });
      permission.getTracks().forEach((t) => t.stop());
      const devices = await navigator.mediaDevices.enumerateDevices();
      for (const name of ["input", "output"]) {
        const list = devices.filter(
          (d) =>
            d.kind === "audio" + name &&
            d.deviceId &&
            !["default", "communications"].includes(d.deviceId),
        );
        $(name).replaceChildren(
          new Option("Choose " + name, ""),
          ...list.map((d) => new Option(d.label, d.deviceId)),
        );
        if (name === "input") $(name).value = list.find((d) => /Tide/i.test(d.label))?.deviceId || "";
      }
      $("audioPanel").style.display = "flex";
      $("audioPanel").hidden = false;
      $("output").hidden = !AudioContext.prototype.setSinkId;
      report(
        "Select Tide input and headphones. Keep system output away from the Pico to avoid feedback.",
      );
    } catch (e) {
      report(e.message);
    }
  };
  $("monitor").onclick = async () => {
    if (stream) {
      stop();
      report("Monitoring off.");
      return;
    }
    if (!LabSound.enabled) return report("Choose Enable sound first.");
    LabSound.stop();
    const request = ++generation;
    $("monitor").disabled = true;
    try {
      const id = $("input").value,
        sink = $("output").value;
      if (!id || (!$("output").hidden && !sink))
        throw Error("Select the USB input and listening device first.");
      if (/Tide/i.test($("output").selectedOptions[0]?.text)) throw Error("Use headphones for output.");
      context = new AudioContext();
      if (sink) await context.setSinkId(sink);
      if (request !== generation) return;
      await context.resume();
      if (request !== generation) return;
      const input = await navigator.mediaDevices.getUserMedia({
        audio: {
          deviceId: { exact: id },
          channelCount: 2,
          echoCancellation: false,
          noiseSuppression: false,
          autoGainControl: false,
        },
      });
      if (request !== generation || !LabSound.enabled) {
        input.getTracks().forEach(t => t.stop());
        return;
      }
      stream = input;
      const meter = context.createAnalyser();
      meter.fftSize = 1024;
      context.createMediaStreamSource(stream).connect(meter).connect(context.destination);
      const bins = new Uint8Array(meter.frequencyBinCount);
      function frame() {
        meter.getByteFrequencyData(bins);
        draw(bins);
        raf = requestAnimationFrame(frame);
      }
      frame();
      $("monitor").textContent = "Mute monitor";
      report("Monitoring live USB capture. The Pico generates all sound.");
      stream.getAudioTracks()[0].onended = stop;
    } catch (e) {
      stop();
      report(e.message);
    } finally {
      $("monitor").disabled = false;
    }
  };
})();
