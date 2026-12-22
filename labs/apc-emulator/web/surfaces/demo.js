// Standalone workbench glue. Neither the device nor the pages need the UI.
(async () => {
  "use strict";
  const $ = sel => document.querySelector(sel);
  const device = document.createElement("apc-key-25"), virtual = device.ports;
  if (location.protocol !== "file:") $(".brand").hidden = $("#raw").hidden = $("#map-link").hidden = false;
  const text = (node, value) => {
    if (node.textContent !== String(value)) node.textContent = value;
  };
  const pressed = (node, value) => {
    if (node.getAttribute("aria-pressed") !== String(value)) node.setAttribute("aria-pressed", value);
  };
  const labels = labelSurface(device);
  const reader = mountFilePads(device, n => rehearsal.tap(n));
  const tabs = [...document.querySelectorAll("nav [data-slot]")];
  const clock = Array.from({ length: 16 }, () => $("#clock").appendChild(document.createElement("i")));
  const rows = Array.from({ length: 8 }, () => {
    const dt = document.createElement("dt"), dd = document.createElement("dd");
    const name = document.createElement("span"), meter = document.createElement("meter");
    dt.append(name, meter);
    $("#values").append(dt, dd);
    return { name, dd, meter };
  });
  const session = await createSurfaceSession();
  const paintFiles = mountFiles(document);
  let physical, access;
  const preview = ApcPreview(.72);
  const pump = preview.stream(session.render);
  const two = n => String(n+1).padStart(2, "0");
  function paint(view) {
    const { state: s, index } = view;
    device.setKeyLights(surfaceKeyLights(s.routes));
    labels(view, $("#labels").checked);
    tabs.forEach((tab, i) => {
      text(tab, view.titles[i]);
      pressed(tab, !view.files && index === i);
    });
    paintFiles(view);
    reader.update(view.files, !physical && !s.panic);
    if (!view.files) {
      text($("#page"), two(index) + " / " + view.titles[index]);
      text($("#lead"), view.lead);
      text($("#bank"), view.sub);
      text($("#help"), view.help);
      text($("#hint"), view.hint);
      text($("#heading"), view.heading);
      text($("#swap"), "Try " + (view.titles[1] === "Steps" ? "Lanes" : "Steps") + " in slot 2");
      rows.forEach(({ name, dd, meter }, i) => {
        const row = view.info[i];
        text(name, row.name);
        text(dd, row.value);
        const tone = ["Pending","Queued"].includes(row.value) ? "wait" :
          ["Live","Delayed"].includes(row.value) ? "live" : row.value === "Open" ? "off" : "";
        if (dd.dataset.tone !== tone) dd.dataset.tone = tone;
        if (meter.hidden !== (row.level == null)) meter.hidden = row.level == null;
        if (row.level != null) {
          meter.setAttribute("aria-label", row.name + " peak");
          meter.value = Math.max(Math.sqrt(row.level), meter.value * .87);
        }
      });
      const status = $("#status");
      text(status, s.panic ? "Suspended · Resume to play" :
        (view.rejected ? "Rejected · " + view.message : view.message || "Ready · " + view.titles[index]));
      status.classList.toggle("warn", view.rejected || s.panic);
    }
    text($("#play"), s.playing ? "■ Stop" : "▶ Play");
    $("#play").disabled = s.panic;
    pressed($("#rec"), s.recorder >= 0);
    text($("#rec"), s.recorder < 0 ? "● Record" : "■ End take");
    pressed($("#panic"), s.panic);
    text($("#panic"), s.panic ? "Resume" : "Panic");
    text($("#armed"), (s.recorder >= 0 ? "Recording · " + s.tracks[s.recorder].name :
      "Selected · " + s.tracks[view.track].name) + (s.dropped ? " · Dropped " + s.dropped : ""));
    text($("#position"), two(s.bar) + "." + two(s.step));
    text($("#bpm"), s.bpm);
    clock.forEach((el, i) => el.classList.toggle("current", s.playing && i === s.step));
    preview.panic(s.panic);
  }
  const pages = [...ApcPages.defaults];
  pages[1] = [ApcPages.steps, ApcPages.lanes];
  const surface = ApcSurface.create({ ...session, pages, ports: virtual, change: paint,
    feedback(id, bytes) {
      physical?.feedback(id, bytes);
      reader.feedback(bytes);
    }
  });
  const rehearsal = bindFiles({device, session, surface, virtual, isVirtual: () => !physical});
  device.addEventListener("midioutput", ({ detail: d }) => {
    if (physical) return;
    if (d.portId === virtual.panel) rehearsal.stop();
    if (!reader.handle(d)) surface.input(d.portId, d.bytes, d.time);
  });
  const focus = () => { if (!physical) device.focus({ preventScroll: true }); };
  device.addEventListener("focusin", () => {
    pressed($("#keyboard"), true);
    text($("#keyboard"), "Keyboard active");
  });
  device.addEventListener("focusout", () => {
    pressed($("#keyboard"), false);
    text($("#keyboard"), "Enable keyboard");
  });
  $("#keyboard").onclick = focus;
  tabs.forEach((b, i) => b.onclick = () => { rehearsal.stop(); surface.select(i); focus(); });
  $("#files").onclick = () => { rehearsal.stop(); surface.toggleFiles(); focus(); };
  // Keep the piano's keyboard focus when a pointer uses an adjacent command.
  for (const button of document.querySelectorAll("nav button,#file-panel button,#swap"))
    button.addEventListener("mousedown", e => e.preventDefault());
  $("#swap").onclick = () => { surface.select(1, true); focus(); };
  $("#labels").onchange = () => { surface.refresh(); focus(); };
  $("#guide").onclick = () => $("#instructions").showModal();
  $("#connect").onclick = () => $("#ports").showModal();
  $("#instructions").onclose = $("#ports").onclose = focus;
  $("#play").onclick = () => {
    const playing = session.read().playing;
    surface.transport(playing ? "stop" : "play");
    focus();
  };
  $("#panic").onclick = () => { surface.transport(session.read().panic ? "resume" : "panic"); focus(); };
  $("#rec").onclick = () => { surface.transport("record"); focus(); };
  function tempo(delta) {
    session.dispatch({ type: "tempo", bpm: session.read().bpm + delta });
    surface.refresh();
  }
  $("#slower").onclick = () => tempo(-1);
  $("#faster").onclick = () => tempo(1);

  function detach(notice) {
    if (!physical) return;
    surface.rebind(virtual);
    physical.close();
    physical = null;
    $("#file-next").disabled = $("#file-cancel").disabled = false;
    $("#file-example").inert = false;
    $("#device").textContent = "Virtual APC Key 25 mk2" + (notice ? " · " + notice : "");
    $("#detach").hidden = true;
    device.inert = $("#keyboard").disabled = $("#list").hidden = false;
    $("#ports").close();
  }
  $("#list").onclick = async () => {
    try {
      if (!navigator.requestMIDIAccess) throw Error("Web MIDI needs a supported browser and secure context.");
      access = await navigator.requestMIDIAccess({ sysex: false });
      for (const id of ["keybed", "panel", "feedback"]) {
        const ports = id === "feedback" ? access.outputs : access.inputs;
        const select = $("#" + id);
        select.replaceChildren(new Option("Choose a port", ""));
        for (const port of ports.values()) select.add(new Option(port.name || port.id, port.id));
      }
      $("#midi-status").textContent = "";
      $("#choices").hidden = false;
    } catch (e) { $("#midi-status").textContent = e.message; }
  };
  $("#attach").onclick = () => {
    const ports = { keybed: $("#keybed").value, panel: $("#panel").value, feedback: $("#feedback").value };
    try {
      rehearsal.stop();
      surface.release();
      device.releaseAll();
      physical = bindSurfaceMidi({ ports, access, input: surface.input, lost: () => detach("Port lost") });
      surface.rebind(ports);
      $("#device").textContent = "Listening · " + access.inputs.get(ports.panel).name;
      $("#file-next").disabled = $("#file-cancel").disabled = true;
      $("#file-example").inert = true;
      device.inert = $("#keyboard").disabled = $("#list").hidden = $("#choices").hidden = true;
      $("#detach").hidden = false;
      $("#midi-status").textContent = "";
      $("#ports").close();
    } catch (e) { $("#midi-status").textContent = e.message; }
  };
  $("#detach").onclick = () => detach();
  // Register before connecting the device. Its own blur handler generates
  // MIDI releases, which must not commit an unfinished step edit.
  window.addEventListener("blur", () => { rehearsal.stop(); surface.release(); });
  document.addEventListener("focusout", e => {
    if (!physical && e.target === device) surface.release(false);
  }, true);
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) surface.release();
  });
  device.addEventListener("keydown", e => {
    if (e.code === "Escape") surface.release();
  }, true);
  // Tab can leave an Enter-held Track button without leaving the shadow
  // root. Cancel before the component synthesizes its ordinary note-off.
  for (const type of ["pointercancel", "lostpointercapture", "focusout"]) {
    device.shadowRoot.addEventListener(type, e => {
      if (physical || (type === "focusout" && !session.files.active())) return;
      const pad = e.target.closest(".pad,.track");
      if (pad) surface.cancelPad(Number(pad.dataset.note));
    }, true);
  }
  window.addEventListener("pagehide", () => {
    surface.release();
    detach();
  }, true);
  $("#mount").replaceWith(device);
  if (location.hash === "#files" || document.body.hasAttribute("data-files")) {
    surface.select(2);
    surface.toggleFiles();
    if (!reader.slots) rehearsal.tap(32);
  }
  setInterval(pump, 8);
  setInterval(() => surface.refresh(), 1000 / 30);
  focus();
})().catch(error => {
  document.getElementById("status").textContent = "Could not load the session · " + error.message;
  console.error(error);
});
