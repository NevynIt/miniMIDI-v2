// R66 · R31 page adapter. The editor, simulated directory and 1-bit
// framebuffer are in the same WASM module as the music session.
(() => {
  "use strict";
  const modes = ["closed", "browse", "edit", "save", "replace", "boot"];
  const commands = { close: 0, toggle: 1, down: 2, up: 3, cancel: 4, turn: 5, card: 6, fail: 7 };
  const names = { 27: "ESC", 8: "DEL", 13: "OK", 32: "Space" };
  const actions = { save: "Save", replace: "Replace", boot: "Set boot" };
  const padIndex = (n) => (4 - (n >> 3)) * 8 + (n % 8);
  const number = (n) => String(n).padStart(2, "0");

  globalThis.createFilesPage = function (m, read) {
    const field = m._fileField,
      text = (i) => m.UTF8ToString(m._fileText(i));
    const keypad = Array.from({ length: 40 }, (_, n) => {
      const code = m._fileChar(n);
      return names[code] || String.fromCharCode(code);
    });
    let current;
    function event(command, value = 0) {
      // Only a confirmation release can copy the current performance summary.
      const s = command === "up" && value === current?.confirm ? read() : null;
      m._fileEvent(commands[command], value, s?.bpm ?? 0, s?.strips[7].level ?? 0);
      const addr = m._filePixels();
      current = {
        mode: modes[field(0)],
        notice: field(1),
        draft: text(-1),
        cursor: field(2),
        selected: field(3),
        confirm: field(4),
        present: !!field(5),
        boot: field(6),
        writes: field(8),
        marks: field(9),
        fail: !!field(10),
        pending: field(11),
        limit: field(12),
        lines: [0, 1, 2, 3].map(text),
        pixels: m.HEAPU8.slice(addr, addr + 1024),
        entries: Array.from({ length: field(7) }, (_, i) => ({
          name: text(i + 4),
          revision: m._fileRow(i, 0),
          bpm: m._fileRow(i, 1),
          main: m._fileRow(i, 2),
        })),
      };
    }
    event("close");
    function press(note) {
      return () => {
        event("down", note);
        return (cancelled) => event(cancelled ? "cancel" : "up", note);
      };
    }
    function draw(ctx) {
      const f = current,
        editing = f.mode === "edit",
        browsing = f.mode === "browse";
      const pads = [],
        tracks = [],
        knobs = [];
      function pad(note, label, tip, color, mode = 0x96) {
        pads[padIndex(note)] = { label, tip, color, mode, press: press(note) };
      }
      if (editing) {
        keypad.forEach((label, n) => {
          const color =
            { ESC: 4, DEL: 8, OK: 28, Space: 3 }[label] ?? (/^[0-9]$/.test(label) ? 12 : 40);
          const tip = {
            ESC: "Cancel name",
            DEL: "Delete previous character",
            OK: "Preview destination",
          }[label];
          pad(n, label, tip || label, color);
        });
      } else {
        for (let n = 0; n < 40; ++n) pads[n] = { label: "", color: 0 };
        pad(13, "ESC", browsing ? "Close Files" : "Cancel preview", 4);
        if (browsing) {
          pad(32, "Save\nAs", "Enter a performance name", 28);
          if (f.present) {
            pad(39, "Use at\nboot", "Preview boot choice", 12);
            f.entries.forEach((entry, i) => {
              const selected = i === f.selected;
              pad(
                i < 8 ? i + 24 : i + 8,
                number(i + 1) + (i === f.boot ? "\nBoot" : ""),
                "Select " + entry.name,
                selected ? 40 : 36,
                selected ? 0x96 : 0x92
              );
            });
          }
        } else {
          const i = f.confirm - 64;
          tracks[i] = {
            label: actions[f.mode],
            tip: "Confirm " + actions[f.mode],
            lit: true,
            press: press(f.confirm),
          };
        }
      }
      tracks[7] = { label: "Files", tip: "Shift + Track 8 closes Files", lit: true };
      if (editing || browsing) {
        knobs[0] = {
          label: editing ? "Cursor" : "File",
          value: editing ? f.cursor + 1 : f.selected + 1,
          turn: (d) => event("turn", d),
        };
      }
      const main = ctx.state.strips[7];
      knobs[7] = {
        label: "Main",
        value: main.level,
        turn(d) {
          const level = Math.min(127, Math.max(0, main.level + d));
          ctx.send(
            { type: "strip", index: 7, level, pan: main.pan, mute: main.mute, routes: main.routes },
            "Main · " + level
          );
        },
      };
      return { files: f, pads, tracks, knobs };
    }
    return {
      draw,
      snapshot: () => current,
      active: () => current.mode !== "closed",
      shortcut: (held, n) => !!m._fileShortcut(+held, n),
      toggle: () => event("toggle"),
      close: () => {
        if (current.mode !== "closed") event("close");
      },
      card: (present) => event("card", +present),
      fail: (on) => event("fail", +on),
    };
  };
})();

// DOM-only helpers for the lab. None of these commands can confirm a write.
globalThis.mountFiles = function (doc) {
  const $ = (sel) => doc.querySelector(sel);
  const ctx = $("#oled").getContext("2d");
  const frame = ctx.createImageData(128, 64);
  let previous,
    live = "";
  return function paint({ files: f, state: s }) {
    if (f) {
      const current = "Main " + s.strips[7].level + " · Keys " + s.sent[0] + " · Dropped " + s.dropped;
      if (current !== live) $("#file-live").textContent = live = current;
    }
    if (f === previous) return;
    previous = f;
    $(".rack").classList.toggle("naming", !!f);
    $("#guide-panel").hidden = !!f;
    $("#file-panel").hidden = $("#file-live").hidden = !f;
    $("#files").setAttribute("aria-pressed", String(!!f));
    if (!f) return;

    for (let y = 0; y < 64; y++)
      for (let x = 0; x < 128; x++) {
        const i = (128 * y + x) * 4;
        frame.data[i] = 149;
        frame.data[i + 1] = 255;
        frame.data[i + 2] = 220;
        frame.data[i + 3] = f.pixels[128 * (y >> 3) + x] & (1 << (y & 7)) ? 255 : 0;
      }
    ctx.putImageData(frame, 0, 0);
    const copy = f.lines.join(" · ");
    if ($("#oled-text").textContent !== copy) $("#oled-text").textContent = copy;
    $("#file-panel").dataset.state = f.mode;
    const editing = f.mode === "edit",
      browsing = f.mode === "browse";
    const [title, help, hint] = {
      browse: [
        "Files",
        "Choose a numbered pad or turn K1 to browse. Tap Save As to name this set.",
        "Use at boot is a separate choice. Saving keeps the boot selection.",
      ],
      edit: [
        "Name your set",
        "Try J A Z Z, Space, 9 and 1. Tap DEL, then 0. Turn K1 to move the cursor.",
        "1–" + f.limit + " characters · A–Z, 0–9 and spaces. No leading or trailing spaces.",
      ],
      save: [
        "Save this set?",
        "Check the name on the OLED. Press and release Track 1 below the pads to save.",
        "Only the name, tempo and Main level are stored in this simulation.",
      ],
      replace: [
        "Name already in use",
        "Track 2 replaces the entry shown on the OLED. Press and release it to confirm.",
        "The original spelling stays. ESC returns to your draft without replacing anything.",
      ],
      boot: [
        "Use at boot?",
        "Press and release Track 3 to mark the displayed set for startup.",
        "This changes the simulated boot marker only.",
      ],
    }[f.mode];
    $("#file-title").textContent = title;
    $("#file-help").textContent = help;
    $("#file-hint").textContent = hint;
    $("#file-next").hidden = !(editing || browsing);
    $("#file-next").textContent = editing ? "Preview · OK" : "Save As";
    $("#file-cancel").textContent = browsing ? "Close · ESC" : "Cancel · ESC";
    $("#file-example").hidden = !editing;
    $("#file-example").disabled = !!f.draft;
    $("#card-state").textContent = f.present ? "Simulated SD" : "No card";
    $("#card-state").classList.toggle("warn", !f.present);
    $("#save-count").textContent = f.writes + " saved · " + f.marks + " boot changes";
    $("#card").textContent = f.present ? "Remove card" : "Insert card";
    $("#fail").checked = f.fail;
    const list = $("#entries");
    list.replaceChildren();
    if (!f.present) {
      list.textContent = "Directory offline";
      return;
    }
    f.entries.forEach((entry, i) => {
      const li = doc.createElement("li"),
        name = doc.createElement("span"),
        version = doc.createElement("small");
      li.classList.toggle("selected", i === f.selected);
      li.title = entry.bpm + " BPM · Main " + entry.main;
      name.textContent = entry.name;
      version.textContent = "v" + entry.revision;
      li.append(String(i + 1).padStart(2, "0"), name, version);
      if (f.boot === i) li.appendChild(doc.createElement("b")).textContent = "Boot";
      list.append(li);
    });
    const row = list.children[f.selected];
    if (
      row &&
      (row.offsetTop < list.scrollTop ||
        row.offsetTop + row.offsetHeight > list.scrollTop + list.clientHeight)
    )
      list.scrollTop = row.offsetTop;
  };
};

globalThis.bindFiles = function ({ device, session, surface, virtual, isVirtual }) {
  const $ = (sel) => document.querySelector(sel);
  let timer, highlight;
  function stop() {
    clearTimeout(timer);
    highlight?.removeAttribute("data-example");
  }
  function tap(n) {
    if (!isVirtual() || !session.files.active()) return;
    surface.input(virtual.panel, [144, n, 127], performance.timeOrigin + performance.now());
    surface.input(virtual.panel, [128, n, 0], performance.timeOrigin + performance.now());
  }
  $("#file-next").onclick = () => {
    stop();
    tap(session.files.snapshot().mode === "browse" ? 32 : 7);
  };
  $("#file-cancel").onclick = () => {
    stop();
    tap(13);
  };
  $("#card").onclick = () => {
    stop();
    session.files.card(!session.files.snapshot().present);
    surface.refresh();
  };
  $("#fail").onchange = (e) => {
    session.files.fail(e.target.checked);
    surface.refresh();
  };
  $("#file-example").onclick = () => {
    stop();
    const notes = [28, 32, 5, 5, 6, 23, 37, 15, 14];
    let i = 0;
    function next() {
      stop();
      if (!isVirtual() || session.files.snapshot().mode !== "edit" || i === notes.length) return;
      const n = notes[i++];
      highlight = device.shadowRoot.querySelector('.pad[data-note="' + n + '"]');
      highlight.setAttribute("data-example", "");
      tap(n);
      timer = setTimeout(next, 290);
    }
    next();
  };
  return { tap, stop };
};
