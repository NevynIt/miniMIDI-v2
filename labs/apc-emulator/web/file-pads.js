// Files on the virtual mk2. Pad coordinates are stable storage names.
// An optional reader spells a legacy name only, on request.
(() => {
  "use strict";
  const font = {
    A:"25755", B:"65656", C:"34443", D:"65556", E:"74647", F:"74644",
    G:"34553", H:"55755", I:"72227", J:"11152", K:"55655", L:"44447",
    M:[17,27,21,17,17], N:[17,25,21,19,17], O:"25552", P:"65644",
    Q:[14,17,17,18,13], R:"65655", S:"34216", T:"72222", U:"55557",
    V:"55552", W:[17,17,21,27,17], X:"55255", Y:"55222", Z:"71247",
    0:[14,19,21,25,14], 1:"26227", 2:"61247", 3:"61216", 4:"55711",
    5:"74616", 6:"34757", 7:"71122", 8:"75757", 9:"75716",
    " ":"00000", "-":"00700", ".":"00002", "/":"11244", "?":"61202", "!":"22202"
  };
  const columns = name => {
    const strip = [];
    for (const letter of name.toUpperCase()) {
      const glyph = font[letter] ?? font["?"];
      for (let x = typeof glyph === "string" ? 2 : 4; x >= 0; --x)
        strip.push(Array.from(glyph, row => Number(row) & (1 << x) ? 3 : 0));
      strip.push([]);
    }
    strip.pop();
    return strip;
  };
  const tracks = ["Save", "Replace", "Boot", "Load", "–", "Names", "–", "Cancel"];
  const modes = ["save", "replace", "boot", "load"];
  const colors = [28, 8, 48, 36];
  const { coordinate: coord, letter, note } = apcPrinting;
  const padAt = i => 32 - 8 * Math.floor(i / 8) + i % 8;
  const entryPad = i => i < 8 ? i + 24 : i + 8;
  const setText = (node, text) => {
    if (node.textContent !== text) node.textContent = text;
  };

  globalThis.mountFilePads = function (device, tap, recall = false) {
    const $ = sel => document.querySelector(sel);
    const toggle = $("#display"), monitor = $("#monitor"), read = $("#read-pads");
    const params = new URLSearchParams(location.search);
    const switcher = document.createElement("button");
    switcher.id = "file-bank";
    // A session owns exactly one address layout. Changing its printed overlay
    // never changes which gesture a pad accepts.
    const variant = params.get("slots") || document.body.dataset.slots;
    const keyed = variant === "keys";
    let slots = keyed || variant === "grid" || variant === "on";
    const method = keyed ? "Keypad" : "Grid";
    read.before(switcher);
    const guide = document.createElement("section");
    guide.id = "slot-guide";
    guide.innerHTML = '<strong>Files · ' + method + '</strong><h2 aria-live="polite"></h2><p></p>' +
      ('<div>Green saved · violet boot · yellow ' + (keyed ? 'entry' : 'selection') + ' · red blocked</div>') +
      '<div>T1 Save · T2 Replace · T3 Boot' + (recall ? ' · T4 Load' : '') +
      '<br>T6 Names · T8 Cancel</div><small></small>';
    if (location.protocol !== "file:") {
      const other = guide.appendChild(document.createElement("a"));
      other.href = "?slots=" + (keyed ? "grid" : "keys") + "&oled=off#files";
      other.target = "_blank";
      other.rel = "noopener";
      other.textContent = "Compare " + (keyed ? "Grid" : "Keypad") + " in a new tab ↗";
    }
    monitor.after(guide);
    const oled = document.createElement("output");
    oled.id = "slot-oled";
    monitor.append(oled);
    const css = document.createElement("style");
    css.textContent = [
      ':host([data-reading]) .pad .caption,:host([data-slots]) .pad .caption{visibility:hidden}',
      ':host([data-slots][data-labels]) .pad::after{content:attr(data-job);position:absolute;inset:0;display:grid;place-items:center;font:700 1.4cqw Arial;color:white;text-shadow:0 1px 3px #111,0 0 3px #111;z-index:4}',
      ':host([data-slots][data-labels]) .pad[data-led=solid]::after{color:#12211e;text-shadow:none}',
      ':host([data-slots][data-labels]) .track .legend{font-size:0!important}',
      ':host([data-slots][data-labels]) .track .legend:after{content:attr(data-action);font:600 .94cqw Arial;text-transform:none}',
      '@container(max-width:739px){:host([data-slots][data-labels]) .pad::after{font-size:2.9cqw}:host([data-slots][data-labels]) .track .legend:after{font-size:1.75cqw}}'
    ].join("");
    const root = device.shadowRoot;
    root.append(css);
    const controls = [...root.querySelectorAll(".pad,.track")];
    const original = new Map(), consumed = new Set();
    const led = bytes => device.receive(device.ports.feedback, bytes);
    const labels = $("#labels");
    const print = $("#pad-print");
    if (keyed) print.value = "keys";
    apcPrinting.mount(device, labels, print);
    let entry = "";
    let state, selected = -1, timer, reading = false, shift = false, active = false;
    let blocked = "", lastFrame = "", busy = false;

    function feedback(bytes) {
      const n = bytes[1];
      if (n < 40 || (n >= 64 && n < 72)) {
        original.set(n, Array.from(bytes));
        if (active || (reading && n < 40)) return true;
      }
      return led(bytes);
    }
    function restore() {
      for (const bytes of original.values()) led(bytes);
    }
    function stop() {
      clearTimeout(timer);
      if (!reading) return;
      reading = false;
      device.removeAttribute("data-reading");
      read.setAttribute("aria-pressed", "false");
      setText(read, "Read name · T5");
      restore();
    }
    function spell() {
      if (reading) return stop();
      if (read.hidden || document.hidden) return;
      const strip = columns(state.name);
      let offset = Math.min(0, -Math.floor((8 - strip.length) / 2));
      reading = true;
      device.setAttribute("data-reading", "");
      read.setAttribute("aria-pressed", "true");
      setText(read, "Stop text · T5");
      function frame() {
        for (let i = 0; i < 40; ++i)
          led([150, padAt(i), strip[offset + i % 8]?.[Math.floor(i / 8)] || 0]);
        if (offset + 8 >= strip.length) timer = setTimeout(stop, strip.length <= 8 ? 1600 : 700);
        else {
          const delay = offset === 0 ? 550 : 140;
          offset++;
          timer = setTimeout(frame, delay);
        }
      }
      frame();
    }
    const index = n => state.entries.findIndex(name => name.toUpperCase() === coord(n));
    const review = () => modes.indexOf(state.mode);
    function available(i) {
      if (!state.present || selected < 0 || state.running) return false;
      if (index(selected) < 0) return i === 0 && state.entries.length < 12;
      return i === 1 || i === 2 || (i === 3 && recall);
    }
    function paint() {
      if (busy) return;
      const next = !!state && slots;
      if (active && !next) {
        restore();
        for (const button of controls) {
          button.removeAttribute("aria-labelledby");
          if (!button.title || button.title === button.querySelector(".slot-label")?.textContent)
            button.title = button.dataset.prevTip || "";
          delete button.dataset.prevTip;
          button.querySelector(".slot-label")?.remove();
        }
      }
      active = next;
      device.toggleAttribute("data-slots", active);
      document.body.classList.toggle("slot-view", active);
      guide.hidden = oled.hidden = !active;
      switcher.hidden = !state;
      switcher.disabled = state?.mode !== "browse";
      setText(switcher, active ? "Names · T6" : method + " · T6");
      read.hidden = active || toggle.checked || !state?.name;
      if (!active) {
        lastFrame = "";
        return;
      }
      const frame = JSON.stringify([state, selected, entry, blocked, labels.checked]);
      if (lastFrame === frame) return;
      lastFrame = frame;
      device.toggleAttribute("data-labels", labels.checked);
      const pending = review();
      const saved = selected >= 0 && index(selected) >= 0;
      const full = state.entries.length >= 12;
      const error = !state.present ? "No card" : state.running ? "Stop before saving" :
        blocked || (selected >= 0 && !saved && full ? "Directory full" : "");
      const typing = keyed && selected < 0;
      const title = typing ? (entry + "··".slice(entry.length)) + " · Type slot" : selected < 0 ? "Choose a pad" : coord(selected) + " · " +
        (error ? "Blocked" : pending >= 0 ? tracks[pending] + "?" : saved ? "Saved" : "Empty");
      const help = error || (typing ? "Tap A–H, then 1–5, then OK. DEL goes back. ESC clears the entry." : (pending >= 0 ?
        "Tap blinking T" + (pending + 1) + " again to confirm. T8 cancels." +
        (pending === 3 ? " Loading discards unsaved edits. Release keys and Sustain." : "") :
        selected < 0 ? "Columns A–H, rows 1–5 from the top. Try A5 at bottom left." :
        saved ? "Tap T2 to replace, T3 for startup" + (recall ? " or T4 to load." : ".") :
        "Tap T1 to preview a new save here."));
      setText(guide.querySelector("h2"), title);
      setText(guide.querySelector("p"), help);
      setText(guide.querySelector("small"), state.entries.length + " of 12 used, including named sets. " +
        (recall ? "Virtual card." : "Summary only. Reload clears it."));
      setText(oled, title + "\n" + (error || (pending < 0 ? "PAD SLOTS" : "T" + (pending + 1) + " CONFIRM")));
      for (const button of controls) {
        const n = +button.dataset.note, i = n - 64;
        let label;
        if (n < 40) {
          const savedIndex = index(n), focused = selected === n;
          const boot = savedIndex >= 0 && state.boot === savedIndex;
          const color = !state.present ? 4 : focused ? error ? 4 : pending >= 0 ? colors[pending] : 12 :
            boot ? 48 : savedIndex >= 0 ? 28 : 0;
          if (keyed) {
            const key = letter(n);
            const chosen = entry.includes(key);
            const status = error ? 4 : pending >= 0 ? colors[pending] : !saved ? 12 :
              state.boot === index(selected) ? 48 : 28;
            const tint = !state.present ? 4 : typing ? keyColor(key) :
              key === "ESC" ? 4 : chosen ? status : 0;
            led([chosen && pending >= 0 ? 153 : 150, n, tint]);
            button.dataset.job = tint ? key : "";
            label = key + (chosen ? ", selected" : tint ? "" : ", inactive");
          } else {
            led([focused && pending >= 0 ? 153 : 150, n, color]);
            button.dataset.job = !state.present ? "Offline" : focused && pending >= 0 ? tracks[pending] + "?" :
              focused && error ? "Blocked" : boot ? "Boot" : savedIndex >= 0 ? "Saved" : "";
            label = coord(n) + (focused ? ", selected" : "") + (boot ? ", boot" : savedIndex >= 0 ? ", saved" : ", empty");
          }
        } else {
          label = i === 3 && !recall ? "–" : tracks[i];
          button.querySelector(".legend").dataset.action = label;
          const offered = i === 7 || (pending < 0 && (i === 5 || available(i)));
          led([144, n, pending === i ? 2 : +offered]);
          label = "Track " + (i + 1) + ", " + label;
        }
        let desc = button.querySelector(".slot-label");
        if (!desc) {
          desc = button.appendChild(document.createElement("span"));
          desc.id = "slot-" + n;
          desc.hidden = true;
          desc.className = "slot-label";
          button.setAttribute("aria-labelledby", desc.id);
        }
        if (!("prevTip" in button.dataset)) button.dataset.prevTip = button.title;
        setText(desc, label);
        button.title = labels.checked ? label : "";
      }
    }
    function update(file, enabled = true) {
      const mode = typeof file?.mode === "number" ?
        (file.loading ? "load" : ["closed","browse","edit","save","replace","boot"][file.mode]) :
        file?.mode;
      const before = state;
      if (!enabled || !mode || mode === "closed") {
        state = null;
        entry = "";
        selected = -1;
        blocked = "";
      } else {
        const entries = file.directory ?? file.entries.map(row => row.name);
        state = {
          mode, entries, present: file.present !== false,
          running: recall && !!(file.playing || file.paused || file.armed),
          boot: recall ? entries.indexOf(file.boot) : file.boot,
          name: mode === "browse" || mode === "load" || mode === "boot" ?
            (file.present === false ? "" : entries[file.selected]) : file.lines[1],
        };
        if (slots && !busy && mode === "edit") blocked = file.lines[2];
        if (!before && mode !== "browse") slots = false;
      }
      if (reading && (before.mode !== state?.mode || before.name !== state?.name)) stop();
      paint();
    }
    function keyColor(key) {
      if (key === "ESC") return 4;
      if (key === "DEL" && entry.length) return 8;
      if (key === "OK" && entry.length === 2) return 28;
      if (entry.includes(key)) return 12;
      if (entry.length === 0 && /^[A-H]$/.test(key)) return 36;
      if (entry.length === 1 && /^[1-5]$/.test(key)) return 36;
      return 0;
    }
    function typeKey(n) {
      const key = letter(n);
      if (selected >= 0) return;
      if (key === "DEL") entry = entry.slice(0, -1);
      else if (key === "OK" && entry.length === 2) {
        selected = (5 - Number(entry[1])) * 8 + "ABCDEFGH".indexOf(entry[0]);
        blocked = "";
      } else if (keyColor(key) === 36) entry += key;
      paint();
    }
    function switchView() {
      if (state?.mode !== "browse") return;
      stop();
      selected = -1;
      blocked = "";
      entry = "";
      slots = !slots;
      paint();
    }
    // Only the existing editor can make a preview. The private virtual host
    // receives directory, character, OK and ESC pads, never a confirmation.
    // The second real Track press/release goes to the normal host unmodified.
    function cancel() {
      if (state && state.mode !== "browse") tap(13);
      if (state?.mode === "edit") tap(13);
      blocked = "";
      paint();
    }
    function preview(i) {
      busy = true;
      blocked = "";
      try {
        if (i < 2) {
          tap(32);
          for (const letter of coord(selected)) {
            if (state?.mode !== "edit") break;
            tap(note(letter));
          }
          if (state?.mode === "edit" && state.name === coord(selected)) tap(7);
        } else {
          tap(entryPad(index(selected)));
          if (state?.mode === "browse" && state.name?.toUpperCase() === coord(selected))
            tap(i === 2 ? 39 : 33);
        }
        if (!state || review() !== i || state.name?.toUpperCase() !== coord(selected)) {
          cancel();
          blocked = "Preview unavailable. Check the card and take length.";
        }
      } finally {
        busy = false;
        paint();
      }
    }
    function handle({cable, bytes: [status,n,v]}) {
      if (cable !== 1) return false;
      if (status === 176) {
        if (n === 48) {
          stop();
          if (active && !keyed && state.mode === "browse" && v && v !== 64) {
            const delta = v < 64 ? v : v - 128;
            const current = selected < 0 ? (delta > 0 ? -1 : 40) : padAt(selected);
            selected = padAt(Math.min(39, Math.max(0, current + delta)));
            blocked = "";
            paint();
          }
        }
        return active && n === 48;
      }
      const down = status === 144 && v > 0;
      if (n === 98) shift = down;
      if (!down) return consumed.delete(n);
      if (consumed.has(n)) return true;
      if (n === 68 && !shift && !read.hidden) spell();
      else {
        stop();
        if (!state) return false;
        if (shift && active && n < 40) {
          consumed.add(n);
          return true;
        }
        if (shift) return false;
        if (n === 69 && state.mode === "browse") switchView();
        else if (!active) return false;
        else if (n === 71 || (keyed && n === 13)) {
          if (state.mode === "browse") {
            selected = -1;
            entry = "";
          }
          cancel();
        } else if (keyed && n < 40) typeKey(n);
        else if (n < 40) {
          if (state.mode === "browse") {
            selected = n;
            blocked = "";
            paint();
          }
        } else if (n >= 64 && n < 72) {
          if (review() === n - 64 && !blocked && available(n - 64)) return false;
          if (state.mode === "browse" && available(n - 64)) preview(n - 64);
        } else return false;
      }
      consumed.add(n);
      return true;
    }
    function display() {
      stop();
      monitor.hidden = !toggle.checked;
      paint();
    }
    toggle.checked = params.get("oled") !== "off" && !document.body.hasAttribute("data-no-oled");
    toggle.addEventListener("change", () => { display(); device.focus({preventScroll:true}); });
    for (const [button, action] of [[read, spell], [switcher, switchView]]) {
      button.addEventListener("mousedown", e => e.preventDefault());
      button.onclick = () => { action(); device.focus({preventScroll:true}); };
    }
    function clear() { shift = false; consumed.clear(); stop(); }
    window.addEventListener("pagehide", clear);
    window.addEventListener("blur", clear);
    document.addEventListener("visibilitychange", () => { if (document.hidden) clear(); });
    display();
    return {feedback, update, handle, get slots() { return slots; }, get active() { return active; }};
  };
})();
