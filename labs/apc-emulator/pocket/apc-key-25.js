/*!
 * APC Key 25 mk2 browser controller. Adapted from NevynIt's GridPico
 * web/apc/index.html (2fa0706), including shortcuts, input ownership,
 * panel layout, LED palette and timing. Akai protocol v1.1, pp. 1–8, 14–15.
 *
 * Load once as a classic script. Add <apc-key-25></apc-key-25> to the page.
 * const apc = document.querySelector("apc-key-25")
 * apc.addEventListener("midioutput", e => console.log(e.detail.portId, e.detail.bytes))
 * apc.receive(apc.ports.feedback, [0x96, 0, 0x15])
 *
 * MIT License
 *
 * Copyright (c) 2026 NevynIt
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
(() => {
  "use strict";
  if (customElements.get("apc-key-25")) return;

  const shortcuts = "ZSXDCVGBHNJMQ2W3ER5T6Y7UI";
  const blackOffsets = { 1: -.08, 3: .08, 6: -.12, 8: 0, 10: .12 };
  const names = ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"];
  const scenes = ["Clip Stop", "Solo", "Mute", "Rec Arm", "Select"];
  const tracks = ["Up", "Down", "Left", "Right", "Volume", "Pan", "Send", "Device"];

  // Akai Communications Protocol v1.1, pp. 3–6. Keep the hex palette indexed by velocity.
  const padPalette = `
  000000 1E1E1E 7F7F7F FFFFFF FF4C4C FF0000 590000 190000
  FFBD6C FF5400 591D00 271B00 FFFF4C FFFF00 595900 191900
  88FF4C 54FF00 1D5900 142B00 4CFF4C 00FF00 005900 001900
  4CFF5E 00FF19 00590D 001902 4CFF88 00FF55 00591D 001F12
  4CFFB7 00FF99 005935 001912 4CC3FF 00A9FF 004152 001019
  4C88FF 0055FF 001D59 000819 4C4CFF 0000FF 000059 000019
  874CFF 5400FF 190064 0F0030 FF4CFF FF00FF 590059 190019
  FF4C87 FF0054 59001D 220013 FF1500 993500 795100 436400
  033900 005735 00547F 0000FF 00454F 2500CC 7F7F7F 202020
  FF0000 BDFF2D AFED06 64FF09 108B00 00FF87 00A9FF 002AFF
  3F00FF 7A00FF B21A7D 402100 FF4A00 88E106 72FF15 00FF00
  3BFF26 59FF71 38FFCC 5B8AFF 3151C6 877FE9 D31DFF FF005D
  FF7F00 B9B000 90FF00 835D07 392B00 144C10 0D5038 15152A
  16205A 693C1C A8000A DE513D D86A1C FFE126 9EE12F 67B50F
  1E1E30 DCFF6B 80FFBD 9A99FF 8E66FF 404040 757575 E0FFFF
  A00000 350000 1AD000 074200 B9B000 3F3100 B35F00 4B1502
  `.trim().split(/\s+/);
  const padBrightness = [10, 25, 50, 65, 75, 90, 100];
  const divisions = [16, 8, 4, 2, 24, 16, 8, 4, 2];
  const wholeNoteMs = 2000; // 120 BPM preview. External clock steps this timeline at 96 ticks/whole.

  function decodeNote(status, note, velocity) {
    if (status < 0x80 || status > 0x9f) return null;
    if (status < 0x90) velocity = 0;
    if (note < 40) {
      if (!velocity) return { note, mode: "off" };
      const color = "#" + padPalette[velocity];
      if (status <= 0x96) return { note, color, mode: "solid", brightness: padBrightness[status - 0x90] };
      const division = divisions[status - 0x97];
      return { note, color, mode: status <= 0x9a ? "pulse" : "blink", brightness: 100, division };
    }
    // Follow the dedicated LED table (p. 2) for Play and Record. See README for p. 15.
    if (status !== 0x90 && status !== 0x80) return null;
    const red = (note >= 0x40 && note <= 0x47) || note === 0x5d;
    const green = (note >= 0x52 && note <= 0x56) || note === 0x5b;
    if (!red && !green) return null;
    if (!velocity) return { note, mode: "off" };
    const color = red ? "#FF0000" : "#00FF00";
    return velocity === 2 ? { note, color, mode: "blink", brightness: 100, division: 2 }
      : { note, color, mode: "solid", brightness: 100 };
  }

  // Decode the entire range command before painting. Each component is an
  // eight-bit value in two MIDI data bytes, high seven-bit group first.
  function decodeRgb(bytes) {
    if (bytes.length < 16 || bytes.at(-1) !== 0xf7 ||
        ![0xf0, 0x47, 0x7f, 0x4e, 0x24].every((v, i) => bytes[i] === v) ||
        bytes.slice(5, -1).some(v => v > 127)) return null;
    const length = bytes[5] * 128 + bytes[6];
    if (length % 8 || length + 8 !== bytes.length) return null;
    const changes = [];
    for (let i = 7; i < length + 7; i += 8) {
      const [start, end] = bytes.slice(i, i + 2);
      if (start > end || end >= 40) return null;
      let color = "#";
      for (let j = i + 2; j < i + 8; j += 2) {
        if (bytes[j] > 1) return null;
        color += (bytes[j] * 128 + bytes[j + 1]).toString(16).padStart(2, "0").toUpperCase();
      }
      for (let note = start; note <= end; note++) {
        changes.push(color === "#000000" ? { note, mode: "off" }
          : { note, color, mode: "solid", brightness: 100 });
      }
    }
    return changes;
  }

  function decodeFeedback(data) {
    if (!Array.isArray(data) && !(data instanceof Uint8Array)) return null;
    const bytes = Array.from(data);
    if (!bytes.length || bytes.some(v => !Number.isInteger(v) || v < 0 || v > 255)) return null;
    if (bytes[0] === 0xf0) return decodeRgb(bytes);
    if (bytes.length % 3) return null;
    const changes = [];
    for (let i = 0; i < bytes.length; i += 3) {
      if (bytes[i + 1] > 127 || bytes[i + 2] > 127) return null;
      // The p. 7 bulk layout includes Stop All Clips, which has no lamp
      // (pp. 2 and 15). Keep its slot from invalidating other lights.
      if (bytes[i] === 0x90 && bytes[i + 1] === 0x51) continue;
      const change = decodeNote(bytes[i], bytes[i + 1], bytes[i + 2]);
      if (!change) return null;
      changes.push(change);
    }
    return changes.length ? changes : null;
  }

  function button(parent, type, label, legend = "") {
    const el = document.createElement("button");
    el.type = "button";
    el.className = type;
    el.setAttribute("aria-label", label);
    el.title = label;
    const cap = document.createElement("span");
    cap.className = "cap";
    cap.ariaHidden = "true";
    el.append(cap);
    if (legend) {
      const text = document.createElement("span");
      text.className = "legend";
      text.textContent = legend;
      el.append(text);
    }
    parent.append(el);
    return el;
  }

  function buildPanel(root) {
    const panel = root.querySelector(".matrix");
    const transport = root.querySelector(".transport");
    const controls = new Map();
    function add(parent, type, note, label, legend) {
      const el = button(parent, type, label, legend);
      el.dataset.note = note;
      controls.set(note, el);
      return el;
    }
    for (let row = 0; row < 5; row++) {
      for (let col = 0; col < 8; col++) {
        const note = (4 - row) * 8 + col;
        const pad = add(panel, "pad", note, `Pad ${note}, row ${row + 1}, column ${col + 1}`);
        pad.tabIndex = note === 32 ? 0 : -1;
      }
      add(panel, "scene", 0x52 + row, `Scene ${row + 1} · ${scenes[row]}`, scenes[row]);
    }
    tracks.forEach((name, i) => {
      add(panel, "track", 0x40 + i, `Track ${i + 1} · ${name}`, ["▲", "▼", "◀", "▶"][i] ?? name);
    });
    add(panel, "scene stop", 0x51, "Stop all clips", "Stop all clips");
    const knobs = root.querySelector(".knobs");
    for (let i = 0; i < 8; i++) {
      const knob = button(knobs, "knob", `Knob ${i + 1}, drag vertically or use arrow keys`, "K" + (i + 1));
      knob.dataset.cc = 0x30 + i;
    }
    button(transport, "sustain", "Sustain", "Sustain");
    for (const [direction, sign] of [["down", "−"], ["up", "+"]]) {
      const el = button(transport, direction, "Octave " + direction, "Oct " + sign);
      el.firstElementChild.appendChild(document.createElement("span")).className = "oct-lamp";
    }
    add(transport, "play", 0x5b, "Play / Pause", "▶ / Ⅱ");
    add(transport, "record", 0x5d, "Record", "●");
    add(transport, "shift", 0x62, "Shift", "Shift");
    return controls;
  }

  function buildKeys(root) {
    const bed = root.querySelector(".keybed");
    let white = 0;
    return Array.from(shortcuts, (shortcut, i) => {
      const offset = blackOffsets[i % 12];
      const key = button(bed, offset === undefined ? "key" : "key black", "", shortcut);
      key.tabIndex = -1;
      key.dataset.index = i;
      key.setAttribute("aria-keyshortcuts", shortcut);
      if (offset === undefined) white++;
      else key.style.left = (white + offset) * 100 / 15 + "%";
      return key;
    });
  }

  class ApcKey25 extends HTMLElement {
    #ports = Object.freeze({ keybed: 0, panel: 1, feedback: 1 });
    #velocity = 96;
    #octave = 0;
    #controls;
    #keys;
    #inputs = new Map();   // pointer ID or keyboard code -> physical control
    #held = new Map();     // control -> owner count and original release message
    #drags = new Map();
    #lights = new Map();
    #animations = new Map();
    #externalClock = false;
    #ticks = 0;
    #lifetime;

    constructor() {
      super();
      const root = this.attachShadow({ mode: "open" });
      root.innerHTML = template;
      this.#controls = buildPanel(root);
      this.#keys = buildKeys(root);
      this.#transpose(0);

      root.addEventListener("pointerdown", e => this.#pointerDown(e));
      root.addEventListener("pointermove", e => this.#pointerMove(e));
      for (const type of ["pointerup", "pointercancel", "lostpointercapture"]) {
        root.addEventListener(type, e => {
          const knob = this.#drags.get(e.pointerId);
          if (knob && !knob.moved && type === "pointerup") this.#turn(knob.el, 1);
          this.#release(e.pointerId);
        });
      }
      root.addEventListener("click", e => {
        // Activation without a pointer or a key sequence (assistive technology).
        const el = e.target.closest("button");
        if (!el || e.detail || e.pointerType) return;
        if (el.matches(".knob")) this.#turn(el, 1);
        else {
          this.#press("click", el);
          this.#release("click");
        }
      });
      this.addEventListener("keydown", e => this.#keyDown(e));
      this.addEventListener("keyup", e => this.#release(e.code));
      this.addEventListener("focusout", () => this.releaseAll());
      root.addEventListener("focusout", e => {
        for (const code of ["Space", "Enter", "NumpadEnter"]) {
          if (this.#inputs.get(code) === e.target) this.#release(code);
        }
      });
    }

    connectedCallback() {
      if (!this.hasAttribute("tabindex")) this.tabIndex = 0;
      if (!this.hasAttribute("role")) this.setAttribute("role", "group");
      if (!this.hasAttribute("aria-label")) this.setAttribute("aria-label", "APC Key 25 mk2");
      this.#lifetime = new AbortController();
      const options = { signal: this.#lifetime.signal };
      const doc = this.ownerDocument;
      const release = () => this.releaseAll();
      doc.defaultView.addEventListener("blur", release, options);
      doc.defaultView.addEventListener("pagehide", release, options);
      doc.addEventListener("visibilitychange", () => { if (doc.hidden) release(); }, options);
    }

    disconnectedCallback() {
      this.#lifetime.abort();
      this.releaseAll();
      this.clearLeds();
      this.#octaveLights(false);
    }

    get ports() { return this.#ports; }
    set ports({ keybed, panel, feedback }) {
      for (const id of [keybed, panel, feedback]) {
        if (typeof id === "string" ? !id.trim() : !Number.isSafeInteger(id) || id < 0) {
          throw new TypeError("Expected three nonempty string or nonnegative integer port IDs");
        }
      }
      if (keybed === panel) throw new TypeError("The two output ports must be distinct");
      if (this.ports.keybed !== keybed || this.ports.panel !== panel) this.releaseAll();
      if (this.ports.feedback !== feedback) this.clearLeds();
      this.#ports = Object.freeze({ keybed, panel, feedback });
    }

    get velocity() { return this.#velocity; }
    set velocity(n) {
      if (!Number.isInteger(n) || n < 1 || n > 127) throw new RangeError("Velocity must be 1–127");
      this.#velocity = n;
    }

    get octave() { return this.#octave; }

    #send(cable, bytes) {
      const portId = cable === 0 ? this.ports.keybed : this.ports.panel;
      const time = performance.timeOrigin + performance.now();
      const detail = Object.freeze({ portId, cable, time, bytes: Object.freeze(bytes) });
      this.dispatchEvent(new CustomEvent("midioutput", { detail }));
    }

    // Incoming LED messages never dispatch midioutput. A duplicate write
    // succeeds without restarting a pulse that is already in progress.
    receive(portId, bytes) {
      if (portId !== this.ports.feedback) return false;
      if (this.externalClock && (Array.isArray(bytes) || bytes instanceof Uint8Array) &&
          bytes.length === 1 && (bytes[0] === 0xf8 || bytes[0] === 0xfa)) {
        this.#ticks = bytes[0] === 0xfa ? 0 : (this.#ticks + 1) % 96;
        for (const animation of this.#animations.values()) this.#sync(animation);
        return true;
      }
      const changes = decodeFeedback(bytes);
      if (!changes) return false;
      for (const change of changes) this.#paint(change);
      return true;
    }

    led(note) { return this.#lights.get(note) ?? null; }

    clearLeds() {
      for (const note of this.#lights.keys()) this.#paint({ note, mode: "off" });
    }

    get externalClock() { return this.#externalClock; }
    set externalClock(enabled) {
      this.#externalClock = Boolean(enabled);
      this.#ticks = 0;
      for (const animation of this.#animations.values()) {
        if (enabled) this.#sync(animation);
        else animation.play();
      }
    }

    #sync(animation) {
      animation.pause();
      animation.currentTime = this.#ticks * wholeNoteMs / 96;
    }

    #paint(change) {
      const { note, color, mode, brightness, division } = change;
      const previous = this.led(note);
      if (previous && previous.mode === mode && previous.color === color &&
          previous.brightness === brightness && previous.division === division) return;
      this.#animations.get(note)?.cancel();
      this.#animations.delete(note);
      const el = this.#controls.get(note);
      const cap = el.firstElementChild;
      if (mode === "off") {
        this.#lights.delete(note);
        delete el.dataset.led;
        el.removeAttribute("aria-description");
        cap.style.removeProperty("--light");
        return;
      }
      this.#lights.set(note, Object.freeze(change));
      el.dataset.led = mode;
      el.setAttribute("aria-description", `${mode} ${color} ${brightness}%`);
      cap.style.setProperty("--light", `color-mix(in srgb, ${color} ${brightness}%, #18181c)`);
      if (division) {
        const pulse = mode === "pulse";
        const animation = cap.animate([
          { opacity: 1, easing: pulse ? "ease-in-out" : "steps(1, end)" },
          { opacity: pulse ? .18 : .08, easing: pulse ? "ease-in-out" : "steps(1, end)" },
          { opacity: 1 },
        ], { duration: wholeNoteMs / division, iterations: Infinity });
        this.#animations.set(note, animation);
        if (this.externalClock) this.#sync(animation);
      }
    }

    // Jill's observation of the mk2. These lamps are local to the keyboard.
    // They never consume a MIDI address, clock tick or host LED reset.
    #octaveLights(animate) {
      const count = Math.abs(this.octave);
      const reduced = this.ownerDocument.defaultView?.matchMedia("(prefers-reduced-motion: reduce)").matches;
      for (const [selector, dir] of [[".down", -1], [".up", 1]]) {
        const button = this.shadowRoot.querySelector(selector);
        const lamp = button.querySelector(".oct-lamp");
        for (const a of lamp.getAnimations()) a.cancel();
        const on = Math.sign(this.octave) === dir;
        lamp.style.opacity = on ? "1" : "0";
        button.setAttribute("aria-description", on ? count + " octaves from centre" : "Off");
        if (!animate || reduced || (count && !on)) continue;
        // Start dark so that counting back down is visible even on a lit lamp.
        // At centre both flash in sync, then settle to the unlit base state.
        lamp.animate([{ opacity: 0, easing: "steps(1, end)" },
                      { opacity: 1, offset: .38 }, { opacity: 1 }],
                     { duration: 360, iterations: count || 1 });
      }
    }

    // Key lights are a display layer. Never echo them to the APC MIDI port.
    #guide = null;
    setKeyLights(guide) {
      if (guide instanceof Uint8Array) {
        if (guide.length !== 73) throw new RangeError("Key light table");
        if (this.#guide instanceof Uint8Array && guide.every((v,i) => v === this.#guide[i])) return;
        this.#guide = guide.slice();
      } else this.#guide = guide;
      this.#paintKeys();
    }
    keyColours(n) {
      if (n < 0 || n > 127) return [];
      const g = this.#guide;
      if (typeof g === "function") return g(n);
      if (!g || g === "pitch") return ["#" + padPalette[[5,9,13,17,21,33,37,41,45,49,53,57][n%12]]];
      const result = [];
      for (let i=0; i<8; ++i) if (g[i]) result.push("#" + padPalette[g[i] === 255 ? g[9+n%g[8]] : g[i]]);
      return result;
    }
    lightKey(key, colours) {
      const signature = colours.join(",");
      if (key.dataset.lights === signature) return;
      key.dataset.lights = signature;
      const stops = colours.map((c,i) => c+" "+(100*i/colours.length)+"%, "+c+" "+(100*(i+1)/colours.length)+"%");
      key.style.setProperty("--guide", colours.length>1 ? "linear-gradient(90deg,"+stops.join(",")+")" : colours[0] || "transparent");
      if (colours.length > 1) key.setAttribute("data-layered", "");
      else key.removeAttribute("data-layered");
    }
    #paintKeys() {
      if (!this.#guide) return;
      this.#keys.forEach((key,i)=>this.lightKey(key,this.keyColours(48+12*this.octave+i)));
    }

    #transpose(octave) {
      const previous = this.octave;
      this.#octave = Math.min(5, Math.max(-4, octave));
      this.#paintKeys();
      if (previous !== this.octave) this.#octaveLights(previous !== 0);
      this.shadowRoot.querySelector(".octave").textContent =
        "Oct " + (this.octave > 0 ? "+" : "") + this.octave;
      this.#keys.forEach((key, index) => {
        const note = 48 + 12 * this.octave + index;
        // Keep pointer capture on already held keys at the partial top octave.
        key.setAttribute("aria-disabled", String(note > 127));
        key.title = note > 127 ? "Above MIDI range"
          : `${names[note % 12]}${Math.floor(note / 12) - 1}, MIDI note ${note}`;
        key.setAttribute("aria-label", key.title);
      });
    }

    #press(input, el) {
      if (this.#inputs.has(input) || el.getAttribute("aria-disabled") === "true") return;
      this.#inputs.set(input, el);
      const existing = this.#held.get(el);
      if (existing) {
        existing.count++;
        return;
      }
      const state = { count: 1 };
      this.#held.set(el, state);
      el.setAttribute("aria-pressed", "true");
      if (el.matches(".up, .down")) {
        const delta = el.matches(".up") ? 1 : -1;
        const opposite = this.shadowRoot.querySelector(delta === 1 ? ".down" : ".up");
        this.#transpose(this.#held.has(opposite) ? 0 : this.octave + delta);
        return;
      }
      if (el.matches(".sustain")) {
        state.cable = 0;
        state.off = [0xb0, 0x40, 0];
        this.#send(0, [0xb0, 0x40, 127]);
        return;
      }
      const key = el.matches(".key");
      const note = key ? 48 + this.octave * 12 + Number(el.dataset.index) : Number(el.dataset.note);
      state.cable = key ? 0 : 1;
      state.off = [0x80, note, 0];
      this.#send(state.cable, [0x90, note, key ? this.velocity : 127]);
    }

    #release(input) {
      const drag = this.#drags.get(input);
      if (drag) {
        drag.el.removeAttribute("aria-pressed");
        this.#drags.delete(input);
      }
      const el = this.#inputs.get(input);
      if (!el) return;
      this.#inputs.delete(input);
      const state = this.#held.get(el);
      if (--state.count) return;
      this.#held.delete(el);
      el.removeAttribute("aria-pressed");
      if (state.off) this.#send(state.cable, state.off);
    }

    releaseAll() {
      for (const input of this.#inputs.keys()) this.#release(input);
      for (const pointer of this.#drags.keys()) this.#release(pointer);
    }

    #turn(el, steps) {
      const cc = Number(el.dataset.cc);
      for (let i = 0; i < Math.abs(steps); i++) this.#send(1, [0xb0, cc, steps > 0 ? 1 : 127]);
    }

    #pointerDown(e) {
      const el = e.target.closest("button");
      if (!el || e.button !== 0) return;
      e.preventDefault();
      if (e.isPrimary) el.focus({ preventScroll: true });
      el.setPointerCapture(e.pointerId);
      if (el.matches(".knob")) {
        if (el.hasAttribute("aria-pressed")) return;
        this.#drags.set(e.pointerId, { el, y: e.clientY, moved: false });
        el.setAttribute("aria-pressed", "true");
      } else {
        this.#press(e.pointerId, el);
      }
    }

    #pointerMove(e) {
      const drag = this.#drags.get(e.pointerId);
      if (!drag) return;
      const steps = Math.trunc((drag.y - e.clientY) / 8);
      if (!steps) return;
      drag.y -= steps * 8;
      drag.moved = true;
      this.#turn(drag.el, steps);
    }

    #keyDown(e) {
      if (e.code === "Escape") {
        this.releaseAll();
        return;
      }
      if (e.altKey || e.ctrlKey || e.metaKey || e.isComposing) return;
      const focused = this.shadowRoot.activeElement;
      const arrow = { ArrowRight: 1, ArrowLeft: -1, ArrowUp: 8, ArrowDown: -8 }[e.code];
      const activate = ["Space", "Enter", "NumpadEnter"].includes(e.code);
      if ((arrow || activate) && focused?.matches(".knob")) {
        e.preventDefault();
        if (arrow || !e.repeat) this.#turn(focused, arrow < 0 ? -1 : 1);
        return;
      }
      if (arrow && focused?.matches(".pad")) {
        e.preventDefault();
        const note = Number(focused.dataset.note);
        const next = note + arrow;
        if (next >= 0 && next < 40 && (Math.abs(arrow) === 8 || (next >> 3) === (note >> 3))) {
          this.#controls.get(next).focus();
        }
        return;
      }
      let el;
      if (activate) el = focused;
      else if (e.code === "ShiftLeft" || e.code === "ShiftRight") el = this.#controls.get(0x62);
      else if (e.code === "BracketLeft") el = this.shadowRoot.querySelector(".down");
      else if (e.code === "BracketRight") el = this.shadowRoot.querySelector(".up");
      else if (/^(Key[A-Z]|Digit[0-9])$/.test(e.code)) el = this.#keys[shortcuts.indexOf(e.code.at(-1))];
      if (!el) return;
      e.preventDefault();
      if (!e.repeat) this.#press(e.code, el);
    }
  }

  const template = `
    <div class="deck">
      <div class="top">
        <div class="matrix" role="group" aria-label="Clip pads, scenes and tracks">
          <span class="soft">Soft keys</span>
        </div>
        <div class="right">
          <div class="knobs" role="group" aria-label="Relative encoders"></div>
          <div class="transport" role="group" aria-label="Transport and modifiers"></div>
          <output class="octave"></output>
          <div class="model" aria-hidden="true">
            <b>AKAI<small>Professional</small></b><span>APC<small>Key 25</small></span>
          </div>
        </div>
      </div>
      <div class="keybed" role="group" aria-label="Keyboard"></div>
    </div>
    <style>
      :host {
        display: block;
        container-type: inline-size;
        color-scheme: dark;
        -webkit-tap-highlight-color: transparent;
      }
      :host(:focus-visible) { outline: 2px solid #6186db; outline-offset: 5px; border-radius: 6px; }
      * { box-sizing: border-box; }
      .deck {
        position: relative;
        border-inline: 1cqw solid #dc2024;
        border-radius: .65cqw;
        background: linear-gradient(120deg, #303033 0%, #232326 37%, #202022 100%);
        box-shadow: inset 0 2px 2px #ffffff38, inset 0 -3px 4px #000b,
          0 .45cqw 0 #141419, 0 .75cqw 1cqw -.15cqw #11132275, 0 2cqw 4cqw -1.7cqw #19161b80;
        color: #fafafa;
        font: 600 1cqw/1 Arial, Helvetica, sans-serif;
        text-transform: uppercase;
        letter-spacing: .01em;
        user-select: none;
        -webkit-user-select: none;
        padding: 2.4cqw 1.25cqw .38cqw;
      }
      .top { display: grid; grid-template-columns: 63.8% 35.5%; justify-content: space-between; }
      button {
        position: relative;
        border: 0;
        appearance: none;
        background: none;
        font: inherit;
        letter-spacing: inherit;
        text-transform: inherit;
        color: inherit;
        cursor: pointer;
        touch-action: none;
        padding: 0;
        margin: 0;
        outline: none;
        min-width: 0;
      }
      button > * { pointer-events: none; }
      .matrix, .transport, .knobs, .right { position: relative; display: grid; }
      .matrix { grid-template: repeat(6, 4.78cqw) / repeat(8, 1fr) 1.13fr; }
      .soft { position: absolute; top: -1.12cqw; right: 0; width: 12.35%; text-align: center; }
      .cap {
        position: absolute;
        inset: 5% 0 auto;
        display: block;
        margin-inline: auto;
        height: 57%;
        aspect-ratio: 1;
        border-radius: .32cqw;
        background: linear-gradient(#dededd, #cbcbcc);
        box-shadow: 0 0 .15cqw .16cqw #101012, 0 .28cqw .34cqw #0009,
          inset 0 .1cqw .2cqw #fffa, inset 0 -.19cqw .2cqw #0003;
      }
      .legend { position: absolute; bottom: 8%; left: 0; width: 100%; text-align: center; }
      .pad .cap { inset: 10% 6%; width: auto; height: auto; aspect-ratio: auto; }
      [data-led] .cap {
        background: radial-gradient(ellipse at 50% 45%, #ffffff59, #ffffff10 78%, #0001), var(--light);
        box-shadow: 0 0 .15cqw .16cqw #101012, inset 0 .12cqw .15cqw #fff6,
          inset 0 -.21cqw .2cqw #0003, 0 0 .95cqw -.36cqw var(--light);
      }
      .scene .legend { font-size: .88em; }
      .track .cap, .stop .cap { top: 10%; }
      .stop .legend { font-size: .8em; bottom: 6%; }
      .legend, .soft { white-space: nowrap; }
      .track:nth-last-child(-n+5):not(:nth-last-child(2))::before {
        position: absolute; content: ""; height: 1px; background: #999;
        top: 39%; width: 100%; left: 50%;
      }
      .track:nth-last-child(4)::after {
        position: absolute;
        left: 100%;
        top: 39%;
        transform: translate(-50%, -50%);
        content: "Knob\\A Ctrl";
        white-space: pre;
        color: #eee;
        font-size: .78em;
        background: #242426;
        padding: .2em;
      }
      .knobs { grid-template: repeat(2, 1fr) / repeat(4, 1fr); height: 17.9cqw; }
      .right { grid-template-rows: 17.9cqw 1fr; }
      .knob { cursor: ns-resize; }
      .knob .cap {
        top: 7%;
        height: 65%;
        border-radius: 50%;
        background: repeating-conic-gradient(#101012 0deg 4deg, #303034 6deg 9deg, #08080b 10deg);
        box-shadow: 0 0 0 .2cqw #101014, 0 .3cqw .5cqw .2cqw #0009, inset 0 .15cqw .26cqw #fff3;
      }
      .knob .cap::before {
        position: absolute;
        content: "";
        inset: 9%;
        border-radius: 50%;
        background: repeating-conic-gradient(from 25deg, #141417, #414145 21deg, #18181c 55deg, #09090c 90deg);
        box-shadow: inset 0 0 .22cqw .1cqw #000b;
      }
      .knob .legend { bottom: 6%; color: #ddd; }
      .transport { grid-template: repeat(2, 4.78cqw) / repeat(5, 1fr); align-self: end; }
      .transport .cap { aspect-ratio: auto; width: 65%; }
      .record .legend { font-size: 1.3em; bottom: 6%; }
      .model {
        display: flex;
        position: absolute;
        bottom: .1cqw;
        right: 1.1cqw;
        gap: 1.4cqw;
        align-items: center;
        font-size: 2.95cqw;
        line-height: .87;
        text-align: center;
        transform: scaleX(1.16);
        transform-origin: right;
      }
      .model b { font-weight: 1000; }
      .model small { display: block; font-size: .24em; letter-spacing: .14em; }
      .model span { font-size: .72em; font-weight: 600; letter-spacing: -.03em; }
      .model span small { font-size: .66em; letter-spacing: 0; }
      .octave { position: absolute; left: 21%; bottom: 1.1cqw; color: #d3d3d5; }
      .oct-lamp {
        position: absolute; inset: 0; border-radius: inherit; opacity: 0;
        background: radial-gradient(ellipse at 50% 45%, #ff8380, #ff272a);
        box-shadow: inset 0 .11cqw .15cqw #fff9, 0 0 .65cqw -.15cqw #f33;
      }
      .keybed {
        position: relative;
        display: flex;
        height: 25.65cqw;
        margin: 2.8cqw 1.02cqw 0;
        gap: .16cqw;
        background: #111;
        box-shadow: 0 0 .28cqw .23cqw #121214;
      }
      .key {
        flex: 1;
        border-radius: 0 0 .35cqw .35cqw;
        color: #69696c;
        background: linear-gradient(#c2c2c4, #fafaf9 9%, #fff 96%, #e0dfde);
        box-shadow: inset 0 -.38cqw .16cqw #c8c8ca, inset 0 -.55cqw .22cqw #0002;
        font-size: 1.32em;
      }
      .key .cap { display: none; }
      .key .legend { bottom: 9%; }
      .black {
        position: absolute;
        z-index: 1;
        top: 0;
        transform: translateX(-50%);
        height: 61%;
        width: 3.52%;
        background: linear-gradient(90deg, #18181b 2%, #39393b 10%, #29292c 88%, #121213);
        box-shadow: inset 0 .45cqw .55cqw #0009, inset 0 -1.35cqw .05cqw #111,
          inset 0 -1.57cqw .06cqw #414146, 0 .3cqw .26cqw #0005;
        color: #eee;
      }
      .black .legend { bottom: 16%; }
      .key[data-lights]:not([data-lights=""])::before {
        content:""; position:absolute; pointer-events:none; left:50%; top:71%;
        transform:translate(-50%,-50%); width:9px; height:9px;
        width:clamp(6px,1.14cqw,14px); height:clamp(6px,1.14cqw,14px);
        border-radius:12px; background:var(--guide);
        box-shadow:0 0 0 1.5px #17191f,0 0 0 2.3px #ffffff90;
      }
      .key.black[data-lights]::before { top:49% }
      .key[data-layered]::before { width:68% !important }
      .key:is([aria-pressed],[data-score],[data-midi],[data-chord],.sim)::before {
        transform:translate(-50%,-50%) scale(1.24); box-shadow:0 0 0 2px #161820,0 0 6px 3px #fff;
      }
      .key[aria-disabled=true] { opacity: .4; cursor: default; }
      button[aria-pressed] .cap, .key[aria-pressed] {
        outline: max(2px, .27cqw) solid #fb6550;
        outline-offset: -.16cqw;
      }
      button:not(.knob)[aria-pressed] .cap { transform: translateY(.15cqw); }
      .key[aria-pressed] { background: linear-gradient(#c0bdbd, #ffdbcc); color: #111; }
      .black[aria-pressed] { background: #70332f; color: white; }
      button:focus-visible:not([aria-pressed]) .cap, .key:focus-visible:not([aria-pressed]) {
        outline: max(2px, .27cqw) solid #5ecaff;
        outline-offset: .13cqw;
        z-index: 2;
      }
      @media (hover: hover) {
        button:hover .cap, .key:hover { filter: brightness(1.12); }
        .key:not(.black):hover .legend { color: #e13c30; }
      }
      @container (max-width: 739px) {
        .deck { padding-top: 4cqw; font-size: clamp(8px, 1.7cqw, 12px); }
        .top { grid-template-columns: 1fr; gap: 1.6cqw; }
        .matrix { grid-template: repeat(6, max(9cqw, 37px)) / repeat(8, 1fr) 1.38fr; }
        .soft { width: 14.7%; top: -2.35cqw; font-size: min(1.7cqw, 12px); }
        .scene .legend { font-size: 1em; }
        .stop .legend { font-size: min(1.6cqw, 10px); }
        .track:nth-last-child(4)::after { display: none; }
        .cap { border-radius: .65cqw; }
        .right { grid-template-rows: max(13cqw, 46px) max(10cqw, 38px); gap: 2cqw; }
        .knobs { grid-template: auto / repeat(8, 1fr); height: 100%; }
        .transport { grid-template: auto / repeat(6, 1fr); height: 100%; width: 84%; }
        .transport .cap { width: 79%; }
        .octave { left: auto; right: 2%; bottom: 4cqw; }
        .model { display: none; }
        .keybed { height: 36cqw; gap: .26cqw; }
        .key { font-size: 1.18em; }
        .black { width: 4.3%; }
      }
      @container (max-width: 374px) {
        .scene .legend { font-size: 2.2cqw; }
        .stop .legend { font-size: 0; }
        .stop .legend::after { content: "Stop all"; font-size: 2.2cqw; }
        .track .legend { font-size: 2.28cqw; }
      }
    </style>
  `;

  customElements.define("apc-key-25", ApcKey25);
})();
