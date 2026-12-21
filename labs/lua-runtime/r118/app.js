const $ = (id) => document.getElementById(id);
const show = (id, text) => {
  $(id).textContent = text;
};
const ctl = $("desk"),
  palette = ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"];
const pitch = (k) => palette[k % 12] + (Math.floor(k / 12) - 1);
const defaultLua = $("source").value;
let core,
  sendLine,
  compileLua,
  client,
  port,
  head,
  strip,
  clip,
  graph,
  draft,
  drop = false,
  inFlight = false;
let paintTimer,
  playing = false,
  forgotten = null,
  log = [],
  focus = 2,
  slot = 0;
const pads = [];
for (const [i, name] of instruments.entries()) $("track").add(new Option(name, i));
for (let i = 0; i < 5; i++) $("slot").add(new Option(i + 1, i));
$("track").value = "2";
for (let b = 0; b < 2; b++) {
  const bar = document.createElement("div");
  bar.className = "bar";
  $("grid").append(bar);
  for (let i = 0; i < 16; i++) {
    const step = b * 16 + i;
    const pad = document.createElement("button");
    pad.type = "button";
    pad.dataset.step = step;
    pad.onclick = () => {
      if (!$("velocity").reportValidity()) return;
      if (playing) stopPreview();
      const note = +$("brush").value,
        velocity = +$("velocity").value;
      const remove = note < 0 || (draft[step * 2] === note && draft[step * 2 + 1] === velocity);
      draft[step * 2] = remove ? 0 : note;
      draft[step * 2 + 1] = remove ? 0 : velocity;
      draw();
    };
    pads.push(pad);
    bar.append(pad);
  }
}
function message(text, error = false) {
  show("notice", text);
  $("notice").classList.toggle("error", error);
}
function report(text) {
  log.push(text);
  if (log.length > 80) log.shift();
  show("log", log.join("\n"));
  $("log").scrollTop = $("log").scrollHeight;
  show("tally", log.length + " lines");
}
function receipt(a, b, c) {
  show("tx", a);
  show("ack", b);
  show("proof", c);
}
function identity() {
  const local = !port;
  show("target", local ? "Local simulation" : "Alpha · USB CDC");
  $("connect").title = local
    ? "Select the native Alpha M1 USB serial port. No playback commands."
    : "Close the serial link";
  $("target").classList.toggle("online", !local);
  show("connect", local ? (forgotten ? "Reconnect Alpha" : "Connect Alpha") : "Return to local");
  $("preview").hidden = $("demo").hidden = $("fault").hidden = !local;
  show(
    "routing",
    local
      ? "Local votes test the decision only. Preview plays stock APC Live without a remote echo."
      : "The rack must confirm all votes. Only hardware already running an M1 adapter can reply.",
  );
}
function clock() {
  show(
    "position",
    (port ? "USB CDC" : "Local") +
      " · " +
      head.bpm +
      " BPM · Block " +
      (port ? head.block : core._meter(0)) +
      (head.panic ? " · Panic" : head.playing ? "" : " · Stopped"),
  );
}
function paintRack() {
  $("roster").replaceChildren();
  ["Alpha", "Bravo", "Charlie", "Delta"].forEach((name, i) => {
    const card = document.createElement("div"),
      title = document.createElement("b"),
      state = document.createElement("small");
    const online = !!graph.boots[i],
      on = online && (!i || !!(graph.eligible & (1 << i)));
    title.textContent = name;
    state.textContent = online
      ? on
        ? ["Local mix", "Octave", graph.room ? "Long echo" : "Short echo", "Halo"][i]
        : "Available"
      : "Unavailable";
    card.classList.toggle("active", on);
    card.append(title, state);
    $("roster").append(card);
  });
  show("route", "Rack rev " + graph.revision + " · " + graph.status);
}
function param() {
  const raw = $("field").value;
  $("value").value = strip[raw];
  show("number", strip[raw]);
  show(
    "current",
    "Applied " + $("field").selectedOptions[0].text.toLowerCase() + "  " + strip[raw] + " / 127",
  );
  show("rev", "Rev " + strip.revision);
}
function draw() {
  let changed = 0;
  for (let i = 0; i < 32; i++) {
    const p = pads[i],
      j = i * 2;
    const dirty = draft[j] !== clip.cells[j] || draft[j + 1] !== clip.cells[j + 1];
    if (dirty) changed++;
    const key = draft[j],
      v = draft[j + 1];
    p.disabled = !focus;
    const marker = document.createElement("small");
    marker.textContent = String(i).padStart(2, "0");
    p.replaceChildren(marker, document.createTextNode(v ? pitch(key) : "·"));
    p.className = [v ? "on" : "", i === 24 && focus === 2 ? "key" : "", dirty ? "dirty" : ""].join(" ");
    p.title =
      "Step " + i + " · " + (v ? pitch(key) + " · velocity " + v : "rest") + (dirty ? " · edited" : "");
    p.setAttribute("aria-label", p.title);
  }
  show("changes", focus ? (changed ? changed + " changed" : "In sync") : "Kit is read only");
  for (const name of ["brush", "velocity", "compile"]) $(name).disabled = !focus;
  $("send").disabled = !focus || !changed;
  $("grid").hidden = !focus;
  show(
    "hint",
    focus
      ? "Paint a step or tap its note again to clear. Apply writes the draft to RAM. Read Alpha discards the draft."
      : "Kit supports four simultaneous hits. This one-note editor leaves its layers untouched.",
  );
}
function useLocal() {
  port = null;
  client = new MusicClient(async (tx) => {
    report("> " + tx.trim());
    const reply = sendLine(tx);
    if (drop && tx[2] === "C") {
      drop = false;
      report("× Commit reply dropped · no retry");
      throw Error("reply lost");
    }
    report("< " + reply.trim());
    return reply;
  });
  identity();
}
async function refresh() {
  head = await client.hello();
  strip = await client.read(focus, slot);
  clip = focus ? await client.phrase(focus, slot) : { cells: new Uint8Array(64) };
  graph = await client.graph();
  if (graph.boots[0] !== head.boot) throw Error("Alpha restarted");
  draft = clip.cells.slice();
  show("trackTitle", strip.name + "  /  Clip " + (slot + 1));
  show("prompt", strip.name + " ›");
  show(
    "instrument",
    "Program " + strip.program + " · " + (strip.stopped ? "Stopped" : "Slot " + (strip.liveSlot + 1)),
  );
  draw();
  paintRack();
  clock();
  param();
}
function stopPreview() {
  cancelAnimationFrame(paintTimer);
  playing = false;
  if (clip && draft) draw();
  show("phase", "");
  for (const p of pads) p.classList.remove("playing");
  LabSound.stop();
  show("preview", "▶ Play two bars");
}
window.addEventListener("soundmute", stopPreview);
function render(blocks, take) {
  for (let i = 0; i < blocks; i += 50) {
    const n = Math.min(50, blocks - i),
      p = core._advance(n) >> 1;
    if (take) take.push(core.HEAP16.slice(p, p + n * 96));
  }
}
function audition(take, from) {
  const frames = take.reduce((n, b) => n + b.length / 2, 0);
  const left = new Float32Array(frames),
    right = new Float32Array(frames);
  let i = 0;
  for (const b of take)
    for (let k = 0; k < b.length; k += 2, i++) {
      left[i] = b[k] / 32768;
      right[i] = b[k + 1] / 32768;
    }
  if (LabSound.enabled) LabSound.clip(left, right);
  playing = true;
  show("preview", "■ Stop preview");
  const start = performance.now();
  let shown = -1;
  function frame(t) {
    if (!playing) return;
    const d = Math.max(0, t - start);
    if (d * 48 >= frames) {
      stopPreview();
      return;
    }
    const lap = Math.floor(d / 4000);
    if (lap !== shown) {
      shown = lap;
      if (frames === 576000) {
        show("phase", lap === 0 ? "Original · C5" : "Edited · A4 · Pass " + lap);
        const label = lap === 0 ? "C5" : "A4";
        pads[24].lastChild.textContent = label;
        pads[24].setAttribute("aria-label", "Step 24 · " + label);
        pads[24].title = "Step 24 · " + label;
      } else show("phase", "Applied loop");
    }
    const at = Math.floor(((from + d) % 4000) / 125);
    pads.forEach((pad, i) => pad.classList.toggle("playing", i === at));
    paintTimer = requestAnimationFrame(frame);
  }
  frame(start);
}
function guard(fn) {
  return async () => {
    if (inFlight) return;
    inFlight = true;
    ctl.disabled = $("connect").disabled = $("trial").disabled = true;
    try {
      await fn();
    } catch (e) {
      if (port?.closed) {
        await port.close();
        useLocal();
        await refresh();
        message("USB session closed. Local mode restored. Reconnect to check the last edit.", true);
      } else message("Console · " + e.message + ". Read Alpha to refresh.", true);
    } finally {
      inFlight = ctl.disabled = $("connect").disabled = $("trial").disabled = false;
    }
  };
}
async function trial() {
  if (port) return;
  stopPreview();
  log = [];
  core._resetBand();
  useLocal();
  focus = 2;
  slot = 0;
  $("track").value = 2;
  $("slot").value = 0;
  const audio = [];
  await refresh();
  render(3200, audio);
  if (core._meter(4) !== 72) throw Error("expected C5");
  draft[48] = 69;
  drop = true;
  try {
    await client.upload(2, 0, draft, clip.revision, 4000);
  } catch (e) {
    if (e.message !== "reply lost") throw e;
  }
  core._connected(0);
  render(799, audio);
  core._connected(1);
  const before = await client.reconcile();
  if (before.status !== "ready" || before.got.cells[48] !== 72)
    throw Error("unexpected state before boundary");
  report("Block 3999 · old C5, commit ready");
  render(1, audio);
  const after = await client.reconcile();
  if (after.status !== "applied" || after.receipt.at !== 4000 || after.receipt.applied !== 1)
    throw Error("missing readback");
  for (const at of [336000, 528000]) {
    render(4000, audio);
    if (core._meter(3) !== at || core._meter(4) !== 69 || core._meter(6))
      throw Error("unexpected note trace");
    report("A4 · frame " + at + " · " + (core._meter(5) >>> 0).toString(16));
  }
  await refresh();
  receipt("C5 → A4 · Step 24", "Dropped · 0 retries", "Applied once · Block 4,000");
  message("Both passes played A4. Preview includes the original C5 loop followed by the two edited loops.");
  audition(audio, 0);
}
$("trial").onclick = guard(trial);
$("preview").onclick = guard(async () => {
  if (playing) return stopPreview();
  const audio = [],
    from = core._meter(0);
  render(4000, audio);
  clock();
  message("Two bars of the applied mix. The draft stays local until you apply it.");
  audition(audio, from);
});
$("read").onclick = guard(async () => {
  stopPreview();
  await refresh();
  const last = await client.receipt();
  if (last.id) receipt("Request " + last.id, last.status, "Block " + (last.at || last.block));
  message("Read revision " + strip.revision + " from " + (port ? "Alpha." : "the local player."));
});
$("track").onchange = $("slot").onchange = guard(async () => {
  stopPreview();
  focus = +$("track").value;
  slot = +$("slot").value;
  await refresh();
  message("Inspecting " + strip.name + ". Panel focus is unchanged.");
});
$("field").onchange = param;
$("value").oninput = () => show("number", $("value").value);
$("set").onclick = guard(async () => {
  stopPreview();
  await checkSession();
  const prev = strip.revision;
  await client.set(focus, $("field").value, +$("value").value, prev);
  strip = await client.read(focus, slot);
  if (clip.revision === prev && strip.revision === prev + 1) clip.revision = strip.revision;
  param();
  message("Read back " + strip.name + " · " + $("current").textContent + ".");
});
$("restore").onclick = () => {
  $("source").value = defaultLua;
  $("cost").classList.remove("error");
  show("cost", "Build to update the draft.");
};
$("compile").onclick = () => {
  stopPreview();
  const text = $("source").value;
  const error = text.includes("\0") ? "Invalid source" : compileLua(text);
  $("cost").classList.toggle("error", !!error);
  if (error) {
    show("cost", error);
    return;
  }
  draft = core.HEAPU8.slice(core._notes(), core._notes() + 64);
  draw();
  show("cost", "Peak " + core._cost(1) + " B · " + core._cost(0) + " B left");
  message("Built 32 cells in the browser. Review the highlighted changes, then apply.");
};
function reportResult(proof) {
  const r = proof.receipt;
  receipt("Request " + r.id, proof.status, "Block " + (r.at || r.block) + " · Rev " + r.revision);
  const reason = {
    applied: "Confirmed all 32 cells by reading the player. No retry.",
    cpu: "The running player has limited time. Stop playback on Alpha, then apply your draft again.",
    ready: "The draft is queued. Read Alpha after the target block.",
    missing: "The upload was incomplete. The old phrase is still active.",
    stale: "Another edit took priority. Read Alpha before editing again.",
    unknown: "The last decision has changed. Check the applied notes before editing again.",
    superseded: "A later edit changed the phrase or revision. No automatic retry.",
  };
  message(
    reason[proof.status] || "Result " + proof.status + ". The edit was not repeated.",
    proof.status !== "applied",
  );
}
async function checkSession() {
  const next = await client.hello();
  if (next.boot !== head.boot || next.session !== head.session) {
    throw Error("Alpha changed session");
  }
  head = next;
}
$("send").onclick = guard(async () => {
  stopPreview();
  await checkSession();
  const due = port ? head.block + 1200 : 4000 * (Math.floor(head.block / 4000) + 1);
  receipt("Sending 32 cells", "Pending", "Block " + due);
  message("Waiting for the player’s decision…");
  try {
    await client.upload(focus, slot, draft, clip.revision, due);
    if (port) await new Promise((r) => setTimeout(r, 1230));
    else render(due - head.block);
    const proof = await client.reconcile();
    reportResult(proof);
    if (proof.status === "applied") await refresh();
  } catch (e) {
    if (port?.closed && client.pending) forgotten = client.pending;
    receipt("32 cells", e.message, "No automatic retry");
    throw e;
  }
});
$("request").onclick = guard(async () => {
  stopPreview();
  await checkSession();
  if (!port) core._grants($("miss").checked ? 11 : 15);
  try {
    await client.place(+$("room").value, graph, head.block + 200);
    if (port) await new Promise((r) => setTimeout(r, 240));
    else render(200);
    graph = await client.graph();
    paintRack();
    head = await client.hello();
    clock();
    message(
      graph.status === "missing"
        ? "Charlie did not vote. The previous effect remains active."
        : "Placement " + graph.status + " · Rack revision " + graph.revision + ".",
      graph.status !== "applied",
    );
  } finally {
    if (!port) core._grants(15);
  }
});
$("connect").onclick = guard(async () => {
  stopPreview();
  if (port) {
    await port.close();
    useLocal();
    await refresh();
    receipt("32 cells · 4 packets", "Waiting for an edit", "Read the applied notes");
    message("Returned to the local player.");
    return;
  }
  if (!navigator.serial) {
    message("Web Serial is unavailable here. The local player works offline.", true);
    return;
  }
  const selected = await navigator.serial.requestPort({
    filters: [{ usbVendorId: 0xcafe, usbProductId: 0x4052 }],
  });
  const link = await openMusicPort(selected);
  try {
    const remote = new MusicClient(async (tx) => {
      report("> " + tx.trim());
      const rx = await link.exchange(tx);
      report("< " + rx.trim());
      return rx;
    });
    const target = await remote.hello();
    if (target.tracks !== 8 || target.length !== 32) throw Error("unsupported console");
    client = remote;
    port = link;
    identity();
    await refresh();
    message("Connected to Alpha. The instrument owns playback. Changes affect its RAM.");
    receipt("Connected", "Read only so far", "Rev " + strip.revision);
    if (forgotten) {
      const lost = forgotten;
      if (lost.boot !== target.boot)
        message("A different Alpha boot answered. Earlier edit unknown. No retry.", true);
      else {
        const proof = await client.reconcile(lost);
        focus = lost.track;
        slot = lost.slot;
        $("track").value = focus;
        $("slot").value = slot;
        await refresh();
        reportResult(proof);
      }
      forgotten = null;
    }
  } catch (e) {
    await link.close();
    useLocal();
    await refresh();
    throw e;
  }
});
// This prompt is a fixed musical vocabulary. Input is never passed to CDC.
$("terminal").onsubmit = async (event) => {
  event.preventDefault();
  if (inFlight) return;
  const text = $("command").value.trim().toLowerCase();
  const [cmd, arg, extra] = text.split(/\s+/);
  const local = (msg) => {
    show("answer", msg);
    report("› " + text + "  " + msg);
  };
  if (extra !== undefined || !text) return local("Use help for the musical commands.");
  if (cmd === "help" && !arg)
    return local("status · receipt · read · tone, volume, pan, x or y with 0–127 · room short, long or off");
  if ((cmd === "status" || cmd === "receipt") && !arg) {
    await guard(async () => {
      await checkSession();
      if (cmd === "receipt") {
        const r = await client.receipt();
        message(
          r.id
            ? "Request " + r.id + " · " + r.status + " · Block " + (r.at || r.block) + " · Rev " + r.revision
            : "No edits since boot.",
        );
      } else {
        const s = await client.read(focus, slot);
        message(
          s.name +
            " · Tone " +
            s.tone +
            " · Volume " +
            s.volume +
            " · Pan " +
            s.pan +
            " · Sends " +
            s.x +
            "/" +
            s.y +
            " · Rev " +
            s.revision +
            " · Block " +
            head.block,
        );
      }
    })();
  } else if (cmd === "read" && !arg) await $("read").onclick();
  else if (fields.includes(cmd) && /^\d{1,3}$/.test(arg) && +arg <= 127) {
    $("field").value = cmd;
    $("value").value = arg;
    show("number", +arg);
    await $("set").onclick();
  } else if (cmd === "room" && ["short", "long", "off"].includes(arg)) {
    $("room").value = ["short", "long", "off"].indexOf(arg);
    await $("request").onclick();
  } else return local("Unknown musical command or value. Try help.");
  local($("notice").textContent);
  $("command").select();
};
window.addEventListener("pagehide", () => {
  stopPreview();
  if (port) void port.close();
});
async function start() {
  core = await AlphaConsole();
  sendLine = core.cwrap("exchange", "string", ["string"]);
  compileLua = core.cwrap("compilePhrase", "string", ["string"]);
  useLocal();
  await refresh();
  message("Local player ready. Try the test or paint a new phrase below.");
  ctl.disabled = $("connect").disabled = $("trial").disabled = false;
}
start().catch((e) => message("Could not start the local player. " + e.message, true));
