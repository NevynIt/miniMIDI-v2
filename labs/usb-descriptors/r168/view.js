(() => {
  const assets = JSON.parse(document.getElementById("x1-assets").textContent);
  const local = crossingEndpoint(assets);
  // Add a separate X1 player to Studio's simulated device. Its worker owns
  // the sample clock, storage and all applied feedback for this destination.
  window.crossingWorker = (source) => {
    const marker = "spent += performance.now() - start;";
    if (!source.includes(marker)) throw Error("Studio worker clock missing");
    return (
      source.replace(
        marker,
        `
      const mix = xPlayer?.render(frames);
      if (mix) for(let i=0;i<pcm.length;i++) pcm[i]=Math.max(-32768, Math.min(32767,pcm[i]+mix[i]));
      ` + marker,
      ) +
      "\n" +
      document.getElementById("x1-device").textContent +
      `
      let xPlayer;
      const studioMessage = onmessage;
      onmessage = e => {
        if(e.data.raw || !e.data.line?.startsWith('x1 ')) return studioMessage(e);
        xPlayer ??= crossingEndpoint(${JSON.stringify(assets)});
        postMessage({answer:JSON.stringify(xPlayer.dispatch(JSON.parse(e.data.line.slice(3))))});
      };`
    );
  };
  const $ = (id) => document.getElementById("x-" + id);
  const value = (id) => +$(id).value;
  const text = (id, str) => {
    if ($(id).textContent !== str) $(id).textContent = str;
  };
  const pressed = (el, flag) => el.setAttribute("aria-pressed", !!flag);
  const button = (parent, title) => {
    const el = document.createElement("button");
    el.textContent = title;
    $(parent).append(el);
    return el;
  };
  const options = (id, names) => names.forEach((name, i) => $(id).add(new Option(name, i)));
  const list = (n, fn) => Array.from({ length: n }, (_, i) => fn(i));
  const encode = (bytes) => {
    let s = "";
    for (let i = 0; i < bytes.length; i += 16384) s += String.fromCharCode(...bytes.subarray(i, i + 16384));
    return btoa(s);
  };
  const decode = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
  crossingBoard(
    $,
    () => slot,
    () => value("program"),
  );
  const startup = "miniMIDI.Studio.Crossing.v1";
  const names = ["Tines", "Script", "Brass", "Cascade", "Velvet", "Kit", "Hybrid", "Custom"];
  const pages = [
    "MIDI",
    "Audio",
    "Mixer",
    "Scenes",
    "Steps",
    "Play",
    "Device",
    "Files",
    "FX",
    "Macros",
    "Edit",
    "Detail",
    "Home",
    "Name",
    "Library",
  ];
  const ports = ["Keyboard", "A · keys", "A · pads", "P85", "B · keys", "B · pads"];
  let remote = false,
    state,
    slot = 1,
    files,
    preview = false,
    timer,
    midi,
    sustain,
    connected = false;
  let queue = Promise.resolve(),
    busy = 0,
    epoch = 0,
    rendering = false;
  const inputs = new Map();
  function message(str, bad = false) {
    $("msg").dataset.bad = bad;
    text("msg", str);
  }
  async function send(...args) {
    const at = epoch;
    const r = remote ? await Ensemble.send("x1 " + JSON.stringify(args)) : local.dispatch(args);
    if (at !== epoch) throw Error("Player disconnected");
    if (r.error) throw Error(r.error);
    return r;
  }
  function task(fn) {
    const at = epoch;
    ++busy;
    queue = queue
      .then(async () => {
        if (at !== epoch) return;
        try {
          await fn();
        } catch (e) {
          message(e.message, true);
        }
      })
      .finally(() => --busy);
    return queue;
  }
  function click(id, fn) {
    $(id).onclick = () => task(fn);
  }
  async function update(reset = false) {
    state = await send("state");
    paint(reset);
  }
  async function change(...args) {
    await send(...args);
    await update();
    message("Applied · " + (remote ? "Connected player" : "Browser") + " · Generation " + state.gen);
  }
  async function open(bytes) {
    if (!bytes.length || bytes.length > 600000) throw Error("Expected 1–600000 bytes");
    await send("begin", bytes.length);
    for (let i = 0; i < bytes.length; i += 510) {
      if (!(i % 51000)) message("Opening · " + Math.floor((100 * i) / bytes.length) + "%");
      await send("write", i, encode(bytes.subarray(i, i + 510)));
    }
    const next = await send("open");
    ++epoch;
    held.clear();
    stopPreview();
    sustain = null;
    state = next;
    slot = 1;
    paint(true);
    message("Ready · Generation " + state.gen + " · Transport stopped");
  }
  async function download(key, n) {
    if (!Number.isInteger(n) || n < 1 || n > 1600000) throw Error("Invalid transfer size");
    const bytes = new Uint8Array(n);
    for (let i = 0; i < n; i += 4096) {
      const part = decode((await send("read", key, i)).part);
      if (part.length !== Math.min(n - i, 4096)) throw Error("Truncated transfer");
      bytes.set(part, i);
    }
    return bytes;
  }
  async function save() {
    return download("save", (await send("save")).save);
  }
  click("save", async () => {
    const bytes = await save(),
      a = document.createElement("a");
    a.href = URL.createObjectURL(new Blob([bytes]));
    a.download = "Crossing-g" + (state.gen + 1) + ".mmp";
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 30000);
    message("Exported " + bytes.length + " bytes · Startup unchanged");
  });
  click("boot", async () => {
    localStorage.setItem(startup, encode(await save()));
    message("Browser startup saved · Reopens stopped");
  });
  click("clear", () => {
    localStorage.removeItem(startup);
    message("Browser startup cleared");
  });
  click("reset", () => open(decode(assets.project)));
  $("open").onclick = () => $("file").click();
  $("file").onchange = () => {
    const file = $("file").files[0];
    $("file").value = "";
    if (file)
      task(async () => {
        if (file.size > 600000) throw Error("Maximum project size is 600000 bytes");
        await open(new Uint8Array(await file.arrayBuffer()));
      });
  };
  function stopPreview() {
    clearTimeout(timer);
    preview = false;
    mmSound.stop();
  }
  function audition(start = 0, end = 400000) {
    if (!files || !mmSound.enabled) return message("Enable sound first");
    stopPreview();
    preview = true;
    mmSound.pcm(new Int16Array(files.pcm.buffer, start * 4, (end - start) * 2), false, 2);
    timer = setTimeout(() => (preview = false), (end - start) / 48 + 100);
  }
  function clearCheck() {
    files = null;
    tab(Ensemble.active);
    $("hear").disabled = $("after").disabled = true;
    $("laps").replaceChildren();
    text("checks", "Run reference on this player to compare MIDI, stereo and the saved take.");
  }
  async function replay() {
    clearCheck();
    const results = {},
      size = await send("replay");
    const fallback = !window.crypto?.subtle && crossingEndpoint(assets);
    if (fallback) fallback.dispatch(["replay"]);
    for (const key of ["events", "pcm", "after"]) {
      text("checks", "Checking " + key + "…");
      const data = (results[key] = await download(key, size[key]));
      if (fallback) {
        for (let i = 0; i < data.length; i += 4096) {
          const ref = decode(fallback.dispatch(["read", key, i]).part);
          if (ref.length !== Math.min(data.length - i, 4096) || ref.some((v, j) => v !== data[i + j]))
            throw Error(key + " differs");
        }
      } else {
        const hash = new Uint8Array(await crypto.subtle.digest("SHA-256", data));
        if (Array.from(hash, (v) => v.toString(16).padStart(2, "0")).join("") !== assets.hashes[key])
          throw Error(key + " differs from native");
      }
    }
    files = results;
    tab(Ensemble.active);
    text(
      "checks",
      "✓ 59 MIDI events　 ✓ 400,000 stereo frames　 ✓ Generation 3 · " +
        (fallback ? "Local WASM comparison" : "Native SHA-256 match"),
    );
    $("hear").disabled = $("after").disabled = false;
    for (const [label, start] of [
      ["Print", 96000],
      ["Tape", 144000],
      ["Overdub", 192000],
      ["Replay", 240000],
      ["Reopen", 304000],
      ["Undo", 352000],
    ])
      button("laps", label).onclick = () => audition(start, start + 48000);
    message("Reference complete · Live edits preserved");
  }
  click("check", replay);
  $("hear").onclick = () => audition();
  click("after", () => open(files.after));
  document.addEventListener("mm-sound-change", (e) => {
    if (!e.detail && preview) stopPreview();
  });
  function tab(name) {
    if (name === "crossing")
      mmSound.configure(
        "Hear take",
        () => audition(),
        "Run reference, then listen to its complete stereo render.",
        () => !!files,
      );
    else if (preview) stopPreview();
  }
  Ensemble.onPage(tab);
  tab(Ensemble.active);
  function panic() {
    stopPreview();
    sustain = null;
    return change("command", 1, 0);
  }
  click("panic", panic);
  click("resume", () => change("command", 2, 0));
  document.getElementById("panic").addEventListener("click", () => {
    if (state) task(panic);
  });
  function dropInputs() {
    for (const input of inputs.values()) input.onmidimessage = null;
    inputs.clear();
    populate();
  }
  async function target(device) {
    if (device === remote) return;
    if (device) {
      const hello = await Ensemble.send('x1 ["hello"]').catch(() => null);
      if (hello?.v !== 1) {
        $("target").value = "local";
        throw Error(
          "This device lacks Crossing X1. Browser edits retained. Perform and the editors remain available.",
        );
      }
    }
    if (state) {
      await send("command", 1, 0);
      await send("command", 2, 0);
    }
    ++epoch;
    held.clear();
    dropInputs();
    stopPreview();
    clearCheck();
    sustain = null;
    remote = device;
    state = null;
    slot = 1;
    if ((await send("hello")).ready) {
      await update(true);
      message("Attached · Generation " + state.gen);
    } else {
      text("budget", "No project on this player");
      message("Connected · Choose Load Crossing or Open .mmp");
    }
    displayReady();
  }
  function displayReady() {
    document
      .querySelectorAll("#crossing > .xbox:not(.xhero):not(#x-board-box)")
      .forEach((el) => (el.hidden = !state));
    for (const id of ["save", "boot", "panic", "resume"]) $(id).disabled = !state;
  }
  $("target").onchange = () => {
    const device = $("target").value === "device";
    task(() => target(device));
  };
  Ensemble.onStatus((s) => {
    if (connected === !!s) return;
    connected = !!s;
    const opt = $("target").options[1];
    opt.disabled = !s;
    opt.textContent = s ? (s.sim ? "Simulated Pico" : "USB serial · X1") : "Connect or simulate above";
    if (!s && remote) {
      ++epoch;
      remote = false;
      $("target").value = "local";
      state = null;
      dropInputs();
      stopPreview();
      clearCheck();
      sustain = null;
      displayReady();
      task(async () => {
        await update(true);
        message("Disconnected · Browser project restored");
      });
    }
  });
  // The local clock is independent of page selection. Device audio is clocked there.
  setInterval(() => {
    if (!remote && state && rendering) {
      const samples = local.render(768);
      if (!preview && samples && mmSound.enabled && samples.some(Boolean)) mmSound.pcm(samples, true, 2);
    }
  }, 16);
  setInterval(() => {
    if (state && !busy && Ensemble.active === "crossing") task(() => update());
  }, 100);
  document.getElementById("crossing").addEventListener("pointerdown", () => (rendering = true));
  document.getElementById("crossing").addEventListener("keydown", () => (rendering = true));
  function setMidi(role, s, a, b, ticket = state?.tickets[role]) {
    return send("midi", role, ticket || 0, s, a, b);
  }
  function sustainOff() {
    if (!sustain) return;
    const old = sustain;
    sustain = null;
    return setMidi(old.role, old.channel + 176, 64, 0, old.ticket);
  }
  click("sustain", async () => {
    if (sustain) await sustainOff();
    else {
      const role = value("role"),
        channel = role === 101 ? value("channel") : 0;
      await setMidi(role, channel + 176, 64, 127);
      sustain = { role, channel, ticket: state.tickets[role] };
    }
    await update();
  });
  // Capture role, channel, ticket and pitch on press. Changing views or
  // controllers during a hold must never retarget the release.
  const held = new Set();
  function pad(el, source, note) {
    let press;
    const down = () => {
      if (press || !state) return;
      const role = source || value("role"),
        ch = role === 101 ? value("channel") : 0;
      const t = state.tickets[role],
        vel = source ? 127 : value("velocity");
      press = { role, ch, t, epoch };
      held.add(up);
      task(() => setMidi(role, 144 + ch, note, vel, t));
    };
    const up = () => {
      if (!press) return;
      const p = press;
      press = null;
      held.delete(up);
      if (p.epoch === epoch) task(() => setMidi(p.role, 128 + p.ch, note, 0, p.t));
    };
    el.onpointerdown = (e) => {
      if (e.button !== 0) return;
      el.setPointerCapture(e.pointerId);
      down();
    };
    el.onpointerup = el.onlostpointercapture = el.onpointercancel = up;
    el.onkeydown = (e) => {
      if ([" ", "Enter"].includes(e.key)) {
        e.preventDefault();
        down();
      }
    };
    el.onkeyup = (e) => {
      if ([" ", "Enter"].includes(e.key)) up();
    };
    el.onblur = () => {
      if (!el.matches(":active")) up();
    };
    el.onclick = (e) => {
      if (!e.detail && !e.pointerType && !press) {
        down();
        up();
      }
    };
  }
  const release = () => {
    for (const off of held) off();
  };
  window.addEventListener("blur", release);
  Ensemble.onPage(release);
  const channelNames = list(16, (i) => i + 1);
  options("channel", channelNames);
  options("source", channelNames);
  options("program", names.slice(0, 7));
  options("track", channelNames.slice(0, 8));
  $("track").value = 2;
  for (let n = 48; n <= 72; n++) {
    const name = ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"][n % 12];
    const el = button("keys", n % 12 === 0 ? "C" + (n / 12 - 1) : "");
    el.setAttribute("aria-label", name + (Math.floor(n / 12) - 1));
    if (name.includes("♯")) el.className = "xsharp";
    pad(el, 0, n);
  }
  function populate() {
    ports.forEach((name, i) => {
      const el = $("port" + i);
      el.replaceChildren(new Option("On screen", ""));
      for (const input of midi?.inputs.values() || []) el.add(new Option(input.name, input.id));
      el.value = inputs.get(i + 101)?.id || "";
    });
  }
  async function assign(role, input) {
    if (input && [...inputs.values()].includes(input)) {
      populate();
      throw Error("Input already assigned");
    }
    const group = [102, 103].includes(role) ? [102, 103] : [105, 106].includes(role) ? [105, 106] : [role];
    const old = inputs.get(role);
    if (old) old.onmidimessage = null;
    inputs.delete(role);
    for (const id of group) if (state.tickets[id]) await send("detach", id, state.tickets[id]);
    for (const id of group) await send("attach", id);
    if (input) {
      inputs.set(role, input);
      input.onmidimessage = ({ data }) => {
        const ticket = state?.tickets[role];
        if (data.length <= 3 && ticket)
          task(() => setMidi(role, data[0], data[1] || 0, data[2] || 0, ticket));
      };
    }
    if (group.includes(sustain?.role)) sustain = null;
    await update();
    populate();
    message(ports[role - 101] + " · " + (input?.name || "On screen"));
  }
  ports.forEach((name, i) => {
    const label = document.createElement("label");
    label.textContent = name;
    const select = document.createElement("select");
    select.id = "x-port" + i;
    select.onchange = () => {
      const input = midi?.inputs.get(select.value);
      task(() => assign(i + 101, input));
    };
    const reset = document.createElement("button");
    reset.textContent = "Reconnect";
    reset.onclick = () => task(() => assign(i + 101, null));
    label.append(select, reset);
    $("ports").append(label);
  });
  populate();
  click("devices", async () => {
    if (!navigator.requestMIDIAccess) throw Error("Web MIDI needs a compatible secure browser");
    midi ??= await navigator.requestMIDIAccess({ sysex: false });
    midi.onstatechange = () => {
      for (const [role, input] of inputs) if (input.state === "disconnected") task(() => assign(role, null));
      populate();
    };
    populate();
    message(midi.inputs.size + " MIDI inputs available");
  });
  click("apply", () => change("edit", 9, ...["first", "count", "pedals", "split"].map(value)));
  click("band", async () => {
    for (const n of [10, 2]) if (!(state.state[0] & (1 << (n - 1)))) await change("sound", n, -1);
    $("role").value = 104;
    message("P85 split · Play below and above C4");
  });
  function selection() {
    $("program").value = state.sounds[slot - 1];
    const lim = state.limits[slot - 1];
    $("min").value = lim & 255;
    $("max").value = lim >> 8;
  }
  const slots = list(16, (i) => {
    const el = button("slots", i + 1);
    el.onclick = () => {
      slot = i + 1;
      selection();
      paint();
    };
    return el;
  });
  click("load", () => change("sound", slot, value("program")));
  click("enable", () => change("sound", slot, -1));
  click("free", () => change("sound", slot, -2));
  click("limit", () => change("edit", 6, slot, value("min"), value("max")));
  $("source").onchange = () => paint();
  click("route", () => change("edit", 7, value("source"), state.routes[value("source")] ^ (1 << (slot - 1))));
  $("path").onchange = () => ($("gain").value = state.gains[value("path")]);
  click("mix", () => change("edit", 8, value("path"), value("gain")));
  const strip = list(32, (i) => {
    const el = button("head", i + 1);
    el.setAttribute("aria-label", "Jump to step " + (i + 1));
    el.onclick = () => task(() => change("command", 6, i));
    return el;
  });
  click("play", () => change("command", 3, +!state.state[1]));
  click("record", () => change("edit", state.record ? 5 : 4, value("track")));
  const panels = list(2, (i) => {
    const panel = document.createElement("section");
    panel.innerHTML =
      '<div class="xrow"><strong>APC ' +
      (i ? "B" : "A") +
      '</strong><select aria-label="Page ' +
      (i ? "B" : "A") +
      '" id="x-page' +
      i +
      '"></select><output id="x-now' +
      i +
      '"></output></div><div class="xgrid xpads" id="x-pads' +
      i +
      '"></div><div class="xrow" id="x-ctrl' +
      i +
      '"></div>';
    $("panels").append(panel);
    options("page" + i, pages);
    $("page" + i).options[13].hidden = true;
    const strip = document.createElement("div");
    strip.className = "xnotes";
    strip.id = "x-notes" + i;
    strip.title = "APC keyboard feedback";
    strip.append(...list(73, () => document.createElement("i")));
    panel.append(strip);
    const detail = document.createElement("output");
    detail.id = "x-detail" + i;
    panel.append(detail);
    $("page" + i).onchange = (e) => {
      const page = +e.target.value;
      task(() => change("page", i, page));
    };
    const role = i ? 106 : 103;
    for (const [name, n] of [
      ["Shift", 98],
      ["Stop", 81],
      ["Play", 91],
      ["Record", 93],
      ["Select", 86],
    ])
      pad(button("ctrl" + i, name), role, n);
    const knob = document.createElement("select");
    knob.setAttribute("aria-label", "Knob " + (i ? "B" : "A"));
    for (let n = 1; n <= 8; n++) knob.add(new Option("Knob " + n, n + 47));
    $("ctrl" + i).append(knob);
    for (const delta of [-1, 1]) {
      const turn = button("ctrl" + i, delta < 0 ? "−" : "+");
      turn.onclick = () =>
        task(async () => {
          await setMidi(role, 176, +knob.value, delta & 127);
          await update();
        });
    }
    return list(40, (k) => {
      const el = button("pads" + i, k + 1);
      el.setAttribute("aria-label", "Pad " + (k + 1));
      pad(el, role, (4 - (k >> 3)) * 8 + (k & 7));
      return el;
    });
  });
  click("wood", () => change("command", 4, state.streams ^ 1));
  click("dusk", () => change("command", 4, state.streams ^ 2));
  click("print", () => change("edit", 1));
  click("dub", () => change("edit", 2));
  click("tape", () => change("command", 5, +!(state.tape & 1)));
  click("undo", () => change("edit", 3));
  function paint(reset = false) {
    const s = state;
    const [mask, playing, , voices, panic, take, , used] = s.state;
    const step = s.head & 255,
      first = (s.head >> 8) & 255;
    const profile = list(4, (i) => (s.profile >>> (8 * i)) & 255);
    if (reset) {
      displayReady();
      selection();
      ["first", "count", "pedals", "split"].forEach((id, i) => ($(id).value = profile[i]));
      $("path").replaceChildren();
      options(
        "path",
        s.gains.map((_, i) => "Path " + (i + 1)),
      );
      $("path").onchange();
    }
    if ($("lights").children.length !== s.keys.length)
      $("lights").replaceChildren(...s.keys.map(() => document.createElement("i")));
    s.keys.forEach((v, i) => {
      const light = $("lights").children[i];
      light.style.background = v & 0xffffff ? "#" + (v & 0xffffff).toString(16).padStart(6, "0") : "#dce4df";
      light.style.boxShadow =
        (v >> 24) & 1 ? "inset 0 0 0 2px #123534" : (v >> 24) & 2 ? "inset 0 -4px #123534" : "none";
      light.title =
        "Note " +
        (profile[0] + i) +
        [" held", " sustained", " selected", " recording", " touched"]
          .filter((_, j) => v & (1 << (j + 24)))
          .join("");
    });
    text(
      "profile",
      "P85 · " +
        profile[1] +
        " keys from " +
        profile[0] +
        " · " +
        profile[2] +
        " pedals · Split at " +
        profile[3],
    );
    text(
      "budget",
      (panic ? "PANIC · Resume to play　" : "") +
        "Slot " +
        slot +
        "　 ·　 " +
        used +
        "/3 pages　 ·　 " +
        voices +
        "/6 voices　 ·　 " +
        s.held +
        " held　 ·　 " +
        Object.keys(s.tickets).length +
        " inputs",
    );
    pressed($("sustain"), sustain);
    slots.forEach((el, i) => {
      const name =
        i === 14 && s.streams & 1 ? "Wood" : i === 15 && s.streams & 2 ? "Dusk" : names[s.sounds[i]];
      const label = i + 1 + " · " + name;
      if (el.textContent !== label) el.textContent = label;
      pressed(el, mask & (1 << i));
      el.setAttribute("aria-current", slot === i + 1);
    });
    text(
      "route",
      (s.routes[value("source")] & (1 << (slot - 1)) ? "Disconnect" : "Connect") + " slot " + slot,
    );
    strip.forEach((el, i) => {
      el.dataset.window = i >= first && i < first + 4;
      el.setAttribute("aria-current", step === i);
    });
    text("play", playing ? "Stop" : "Play");
    text("record", s.record ? "End take " + s.record : "Overdub notes");
    text("song", "Step " + (step + 1) + " · " + s.rows + " events");
    s.panels.forEach((panel, i) => {
      const bytes = decode(panel.lights);
      if (+$("page" + i).value !== panel.page) $("page" + i).value = panel.page;
      const notes = $("notes" + i);
      for (let j = 0; j < 73; j++) {
        const c = bytes[220 + j];
        notes.children[j].style.background = c ? "hsl(" + ((c * 19) % 360) + " 80% 60%)" : "#e7ede7";
      }
      text(
        "detail" + i,
        ["Volume", "Pan", "Send X", "Device", "Send Y"][panel.bank] + " · " + (panel.label || "Ready"),
      );
      text("now" + i, pages[panel.page] + " · Beat " + (1 + panel.beat) + " · Slot " + panel.slot);
      panels[i].forEach((el, k) => {
        const v = bytes[4 * k + 3] || 0;
        el.dataset.led = v;
        el.style.background =
          v === 0
            ? "#e7ede7"
            : v === 3
              ? "#c9fa78"
              : v === 5
                ? "#ff9b83"
                : v === 21
                  ? "#76dfba"
                  : "hsl(" + ((v * 19) % 360) + " 80% 79%)";
        const label =
          panel.page === 11 && k >= 8
            ? k - 7
            : panel.page === 4
              ? k < 32
                ? panel.beat * 4 + (k >> 3) + 1 + "·" + ((k % 8) + 1)
                : "B" + (k - 31)
              : k + 1;
        if (el.textContent !== String(label)) el.textContent = label;
      });
    });
    pressed($("wood"), s.streams & 1);
    pressed($("dusk"), s.streams & 2);
    text("tape", s.tape & 1 ? "Stop tape" : "Play take");
    text(
      "takes",
      (s.tape & 2 ? "Recording · " : "") +
        "Take " +
        take +
        " · Parent " +
        s.parent +
        " · " +
        s.frames +
        " frames",
    );
  }
  displayReady();
  task(async () => {
    let boot;
    try {
      boot = localStorage.getItem(startup);
    } catch {}
    if (boot) {
      try {
        await open(decode(boot));
        return;
      } catch {
        await open(decode(assets.project));
        message("Startup unavailable · Opened Crossing instead", true);
        return;
      }
    }
    await open(decode(assets.project));
  });
})();
