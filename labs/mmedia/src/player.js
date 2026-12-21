import { dialogHeader, onSilence, soundEnabled } from "./sound.js";
export const bindPlayer = (() => {
  const $ = (s, p = document) => p.querySelector(s);
  const dlg = document.createElement("dialog");
  dlg.className = "playerStage";
  dlg.setAttribute("aria-labelledby", "instrument");
  dlg.innerHTML = `<header class="top"><b>mMedia / PLAY</b><button id="closePlay" aria-label="Close player">✕</button></header>
<div class="instrumentNav"><button id="prevCard" aria-label="Previous instrument">‹ Prev</button><small id="cardPos"></small><button id="nextCard" aria-label="Next instrument">Next ›</button></div><div class="instrumentInfo"><div id="picture"></div><div><h3 id="instrument"></h3><div id="patchLabel"></div><small id="patchCount"></small></div></div>
<div id="instrumentStrip" aria-label="Instruments"></div><div class="midiRow"><button id="connectMidi">Connect MIDI</button><select hidden aria-label="MIDI input" id="midiPorts"></select><small id="midiState" role="status"></small></div><select hidden id="patch"></select><label id="bankFile" hidden>Open this bank from the card<input id="fileChoice" type="file" accept=".sf2,.sf3"></label>
<div id="choosePatch"><div class="patchTools"><button id="prevPatch" aria-label="Previous patch">←</button><input id="patchQuery" type="search" aria-label="Search patches" placeholder="Find a patch"><button id="nextPatch" aria-label="Next patch">→</button></div><div class="pageTools"><button id="prevPage" aria-label="Previous patch page">PgUp</button><small id="pageCount"></small><small>1–9, 0 · Pick patch</small><button id="nextPage" aria-label="Next patch page">PgDn</button></div><div id="patchList"></div></div>
<div class="transport"><button id="riff">▶ Try a phrase</button><button id="silence">■ Stop</button><label>Volume <input type="range" min="0" max="100" value="60" id="level"></label></div>
<div class="controls"><button id="down" aria-label="Octave down">−</button><b id="oct"></b><button id="up" aria-label="Octave up">+</button><label>Velocity <input type="range" min="1" max="127" value="96" id="vel"></label></div>
<div id="keys"></div><p id="voice" role="status"></p>
<div class="dsOnly"><div class="rawPreview"><label>Original sample or AIFF preview<select id="sample"></select></label><button id="samplePlay">▶ Play sample</button></div></div><audio hidden muted preload="none"></audio>
<small>Use the keys A W S E D F T G Y H U J K or tap the piano. Space stops playback. ← → step through presets and cross into the next or previous instrument. <span class="dsOnly">Notes use mapped samples, tuning and velocity ranges. Effects, loops and scripted layers are omitted. AIFF previews are limited to 10 seconds.</span></small>`;
  const panel = document.createElement("div");
  panel.className = "audition";
  panel.tabIndex = -1;
  const dock = document.createElement("div");
  dock.className = "instrumentDock";
  const rail = dlg.querySelector("#instrumentStrip");
  panel.append(...dlg.children);
  function scrollButton(label, dir) {
    const b = document.createElement("button");
    b.textContent = dir < 0 ? "‹" : "›";
    b.setAttribute("aria-label", label);
    b.onclick = () =>
      rail.scrollBy({ left: dir * rail.clientWidth * 0.8, behavior: "smooth" });
    return b;
  }
  dock.append(
    scrollButton("Scroll dock left", -1),
    rail,
    scrollButton("Scroll dock right", 1),
  );
  dlg.append(panel, dock);
  document.body.append(dlg);
  function focusPlayer() {
    if (dlg.open) panel.focus({ preventScroll: true });
  }
  dlg.addEventListener("click", (e) => {
    if (e.target === dlg) {
      dlg.close();
      return;
    }
    if (!e.target.closest("input,select,audio,label,header")) focusPlayer();
  });
  rail.addEventListener(
    "wheel",
    (e) => {
      if (
        Math.abs(e.deltaY) > Math.abs(e.deltaX) &&
        rail.scrollWidth > rail.clientWidth
      ) {
        e.preventDefault();
        rail.scrollLeft += e.deltaY * (e.deltaMode === 1 ? 22 : 1);
      }
    },
    { passive: false },
  );
  const q = (s) => $(s, dlg),
    keys = q("#keys"),
    patch = q("#patch"),
    sample = q("#sample"),
    raw = q("audio"),
    voice = q("#voice"),
    level = q("#level"),
    vel = q("#vel");
  const letters = "awsedftgyhujk",
    names = ["C", "C♯", "D", "D♯", "E", "F", "F♯", "G", "G♯", "A", "A♯", "B"];
  let bank,
    base = 60,
    round = 0,
    timers = [],
    playing = new Set(),
    held = new Map();
  let live = null,
    isSF = false,
    request = 0,
    filename = "",
    sfKeys = new Map();
  const list = q("#patchList"),
    query = q("#patchQuery");
  let page = 0,
    results = [],
    currentCard;
  const strip = q("#instrumentStrip");
  function showPlayer() {
    if (!dlg.open) {
      dialogHeader(dlg);
      dlg.showModal();
    }
    focusPlayer();
  }
  function visibleCards() {
    return [...document.querySelectorAll("article:not([hidden])")].filter(
      (el) => !el.closest("section[hidden]") && $(".coverPlay", el),
    );
  }
  let enterLast = false;
  function preparePatches() {
    patch.selectedIndex = enterLast ? patch.length - 1 : 0;
    page = Math.max(0, Math.floor(patch.selectedIndex / 10));
    showPatches();
    list.scrollTop = enterLast ? list.scrollHeight : 0;
  }
  function moveCard(delta, last = false) {
    const cards = visibleCards();
    if (cards.length < 2) return;
    const next =
      cards[(cards.indexOf(currentCard) + delta + cards.length) % cards.length];
    if (last) next.dataset.enterLast = "yes";
    $(".coverPlay", next).click();
  }
  q("#prevCard").onclick = () => moveCard(-1);
  q("#nextCard").onclick = () => moveCard(1);
  function showStrip(el) {
    currentCard = el;
    const cards = visibleCards();
    q("#prevCard").disabled = q("#nextCard").disabled = cards.length < 2;
    q("#cardPos").textContent = cards.indexOf(el) + 1 + " / " + cards.length;
    const frag = document.createDocumentFragment();
    let selected;
    for (const entry of cards) {
      const name = $("strong", entry).textContent,
        b = document.createElement("button"),
        img = $(".cover", entry).cloneNode(true);
      b.type = "button";
      b.title = name;
      b.setAttribute("aria-label", "Open " + name);
      b.setAttribute("aria-pressed", entry === el);
      img.setAttribute("aria-hidden", "true");
      const txt = document.createElement("span");
      txt.textContent = name;
      const count = Number(entry.dataset.presets);
      const badge = document.createElement("span");
      badge.className = "presetBadge";
      badge.dataset.size =
        count === 1
          ? "single"
          : count < 5
            ? "few"
            : count < 10
              ? "several"
              : count < 32
                ? "many"
                : count < 128
                  ? "large"
                  : "full";
      badge.textContent = count === 1 ? "" : String(count);
      badge.setAttribute("aria-hidden", "true");
      const description = count + (count === 1 ? " preset" : " presets");
      b.title = name + " · " + description;
      b.setAttribute("aria-description", description);
      b.append(img, badge, txt);
      if (entry === el) selected = b;
      b.onclick = () => {
        if (entry !== currentCard) $(".coverPlay", entry).click();
      };
      frag.append(b);
    }
    strip.replaceChildren(frag);
    requestAnimationFrame(() => {
      if (!dlg.open || currentCard !== el) return;
      strip.scrollLeft =
        selected.offsetLeft + selected.offsetWidth / 2 - strip.clientWidth / 2;
      panel.scrollTop = 0;
    });
  }
  function showPatches() {
    const choices = [...patch.options];
    q("#choosePatch").hidden = choices.length < 2;
    q("#patchLabel").textContent = choices.length
      ? patch.selectedOptions[0].textContent
      : "";
    q("#patchLabel").title = q("#patchLabel").textContent;
    q("#patchCount").textContent = choices.length
      ? patch.selectedIndex + 1 + " / " + choices.length
      : "";
    const words = query.value.trim().toLowerCase().split(/\s+/);
    results = choices
      .filter((op) => words.every((w) => op.text.toLowerCase().includes(w)))
      .map((op) => op.index);
    const pages = Math.max(1, Math.ceil(results.length / 10));
    page = Math.min(Math.max(0, page), pages - 1);
    q("#pageCount").textContent = "Page " + (page + 1) + " / " + pages;
    q("#prevPage").disabled = page === 0;
    q("#nextPage").disabled = page === pages - 1;
    list.replaceChildren();
    results.slice(page * 10, page * 10 + 10).forEach((i, j) => {
      const b = document.createElement("button");
      b.textContent = choices[i].text;
      b.title = b.textContent;
      b.dataset.shortcut = (j + 1) % 10;
      b.setAttribute("aria-pressed", i === patch.selectedIndex);
      b.type = "button";
      b.dataset.index = i;
      list.append(b);
    });
    if (!list.children.length) list.textContent = "No matching patches";
    list.scrollTop = 0;
  }
  function selectIndex(i) {
    if (i === undefined || !patch.length) return;
    page = Math.max(0, Math.floor(results.indexOf(i) / 10));
    focusPlayer();
    patch.selectedIndex = i;
    showPatches();
    patch.onchange();
  }
  function step(dir) {
    if (!results.length) return;
    const now = results.indexOf(patch.selectedIndex);
    const next = now < 0 ? (dir > 0 ? 0 : results.length - 1) : now + dir;
    if (next >= 0 && next < results.length) return selectIndex(results[next]);
    if (visibleCards().length > 1) return moveCard(dir, dir < 0);
    if (results.length > 1)
      selectIndex(results[dir > 0 ? 0 : results.length - 1]);
  }
  function flip(delta) {
    focusPlayer();
    page += delta;
    showPatches();
  }
  q("#prevPage").onclick = () => flip(-1);
  q("#nextPage").onclick = () => flip(1);
  list.onclick = (e) => {
    if (e.target.dataset.index !== undefined)
      selectIndex(+e.target.dataset.index);
  };
  query.oninput = () => {
    page = 0;
    showPatches();
  };
  query.onkeydown = (e) => {
    if (e.key === "Enter") {
      e.preventDefault();
      focusPlayer();
      selectIndex(results[page * 10]);
    }
  };
  const connect = q("#connectMidi"),
    ports = q("#midiPorts"),
    midiLabel = q("#midiState");
  let access = null,
    port = null,
    opening = 0;
  const sustain = new Set(),
    pending = new Map();
  function silenceMidi() {
    for (const [id, v] of held) {
      if (typeof id === "string" && id.startsWith("m:")) {
        held.delete(id);
        if (v.off) v.off();
        else fade(v);
      }
    }
    pending.clear();
    sustain.clear();
  }
  function incoming(e) {
    if (!dlg.open || document.hidden || !patch.length || (isSF && !live))
      return;
    const [status, n, v] = e.data,
      ch = status & 15,
      kind = status & 240,
      id = "m:" + ch + ":" + n;
    if (kind === 176) {
      if (n === 64) {
        if (v >= 64) sustain.add(ch);
        else {
          sustain.delete(ch);
          for (const [k, c] of pending)
            if (c === ch) {
              pending.delete(k);
              release(k);
            }
        }
      } else if (n === 120 || n === 123) stop();
      return;
    }
    if (kind === 144 && v > 0) {
      pending.delete(id);
      if (held.has(id)) release(id);
      play(n - base, id, v);
    } else if (kind === 128 || kind === 144) {
      if (sustain.has(ch) && held.has(id)) pending.set(id, ch);
      else release(id);
    }
  }
  async function setPort(id) {
    const token = ++opening;
    silenceMidi();
    if (port) {
      port.onmidimessage = null;
      port.close().catch(() => {});
      port = null;
    }
    const next = access?.inputs.get(id);
    if (!next) {
      midiLabel.textContent = "Input off";
      return;
    }
    try {
      await next.open();
      if (token !== opening) return;
      port = next;
      port.onmidimessage = incoming;
      midiLabel.textContent = "Ready · all channels";
    } catch {
      if (token === opening) {
        ports.value = "";
        midiLabel.textContent = "Unavailable. Close other MIDI apps and retry.";
      }
    }
  }
  function updatePorts(first = false) {
    const available = [...access.inputs.values()].filter(
      (p) => p.state !== "disconnected",
    );
    const id = ports.value;
    ports.replaceChildren(
      new Option("MIDI off", ""),
      ...available.map((p) => new Option(p.name || "MIDI input", p.id)),
    );
    ports.hidden = false;
    ports.value = available.some((p) => p.id === id) ? id : "";
    if (first && available.length === 1) ports.value = available[0].id;
    if (first || id !== ports.value) setPort(ports.value);
    if (!available.length) midiLabel.textContent = "Waiting for a MIDI device";
    else if (!ports.value) midiLabel.textContent = "Choose an input";
  }
  ports.onchange = () => {
    setPort(ports.value);
    focusPlayer();
  };
  connect.onclick = async () => {
    if (access) {
      access.onstatechange = null;
      setPort("");
      access = null;
      ports.hidden = true;
      connect.textContent = "Connect MIDI";
      midiLabel.textContent = "";
      return;
    }
    if (!navigator.requestMIDIAccess) {
      midiLabel.textContent = "Use Chrome or Edge on HTTPS or localhost.";
      return;
    }
    connect.disabled = true;
    try {
      access = await navigator.requestMIDIAccess({ sysex: false });
      connect.textContent = "Disconnect";
      access.onstatechange = (e) => {
        if (e.port.type === "input") updatePorts();
      };
      updatePorts(true);
    } catch {
      midiLabel.textContent =
        "MIDI unavailable. Check this site’s MIDI permission.";
    } finally {
      connect.disabled = false;
    }
  };
  window.addEventListener("pagehide", () => {
    if (access) {
      access.onstatechange = null;
      setPort("");
    }
  });
  q("#prevPatch").onclick = () => step(-1);
  q("#nextPatch").onclick = () => step(1);
  function setCover(el) {
    q(".top b").textContent = el.closest("#results.demo")
      ? "mMedia / DEMO"
      : "mMedia / PLAY";
    enterLast = el.dataset.enterLast === "yes";
    delete el.dataset.enterLast;
    q("#picture").replaceChildren($(".cover", el).cloneNode(true));
    query.value = "";
    page = 0;
    showStrip(el);
  }
  function clearLive() {
    stop();
    request++;
    live?.destroy();
    live = null;
  }
  function noteSF(i, id, velocity) {
    if (!live) return;
    const n = base + i,
      key = keys.children[i],
      token = Symbol();
    live.on(n, velocity);
    key?.classList.add("lit");
    voice.textContent = note(n) + "  /  " + patch.selectedOptions[0].text;
    sfKeys.set(n, token);
    const off = () => {
      if (sfKeys.get(n) !== token) return;
      sfKeys.delete(n);
      key?.classList.remove("lit");
      live?.off(n);
    };
    if (id !== undefined) held.set(id, { off, time: performance.now() });
    if (!String(id).startsWith("m:"))
      timers.push(setTimeout(off, id === undefined ? 550 : 12000));
  }
  async function loadBank(file) {
    const id = ++request;
    q("#bankFile").hidden = true;
    voice.textContent = "Loading " + filename + "…";
    try {
      const synth = await window.instrumentEngine.load(filename, file);
      if (request !== id) {
        synth.destroy();
        return;
      }
      live = synth;
      live.volume(level.value / 100);
      patch.replaceChildren(
        ...synth.list.map(
          (p, i) =>
            new Option(
              String(p.isGMGSDrum ? 128 : p.bankMSB).padStart(3, "0") +
                "/" +
                String(p.program).padStart(3, "0") +
                "  " +
                p.name,
              i,
            ),
        ),
      );
      preparePatches();
      setProgram();
      instrumentReady();
    } catch (err) {
      if (request !== id) return;
      voice.textContent =
        "Could not load " +
        filename +
        ". Try selecting the file directly, or free memory by stopping A/B playback.";
      q("#bankFile").hidden = false;
    }
  }
  function setProgram() {
    const p = live.list[patch.selectedIndex];
    live.choose(p);
    base =
      p.isDrum || /drum|muldjord|bass|metamorph|303/i.test(filename) ? 36 : 60;
    draw();
  }
  function openSF(el, name, path) {
    clearLive();
    isSF = true;
    filename = path;
    setCover(el);
    dlg.classList.add("sfmode");
    q("#instrument").textContent = name;
    patch.replaceChildren();
    showPatches();
    q("#fileChoice").value = "";
    vel.value = 96;
    base = 60;
    draw();
    showPlayer();
    loadBank();
  }
  q("#fileChoice").onchange = (e) => {
    const f = e.target.files[0];
    if (!f) return;
    if (f.name.toLowerCase() !== filename.split("/").pop().toLowerCase()) {
      voice.textContent = "Choose " + filename;
      return;
    }
    window.instrumentEngine.names.set(filename, f);
    loadBank(f);
  };
  function note(n) {
    return names[n % 12] + (Math.floor(n / 12) - 1);
  }
  let phraseActive = false;
  function pauseSample() {
    raw.pause();
    raw.muted = true;
    q("#samplePlay").textContent = "▶ Play sample";
  }
  onSilence(() => {
    stop();
    if (dlg.open) instrumentReady();
  });
  function stop() {
    phraseActive = false;
    sustain.clear();
    pending.clear();
    live?.stop();
    sfKeys.clear();
    keys.querySelectorAll(".lit").forEach((k) => k.classList.remove("lit"));

    timers.forEach(clearTimeout);
    timers = [];
    pauseSample();
    for (const v of playing) {
      v.a.muted = true;
      v.a.pause();
      v.key?.classList.remove("lit");
      clearInterval(v.fade);
    }
    playing.clear();
    held.clear();
  }
  function zone(n, velocity = +vel.value) {
    if (isSF) return !!live;
    const ok = (bank.presets[patch.value] || []).filter(
      (z) => z[2] <= n && n <= z[3] && z[4] <= velocity && velocity <= z[5],
    );
    if (!ok.length) return null;
    const nearest = Math.min(...ok.map((z) => Math.abs(n - z[1])));
    const variants = ok.filter((z) => Math.abs(n - z[1]) === nearest);
    return variants[round % variants.length];
  }
  function draw() {
    keys.replaceChildren();
    q("#oct").textContent = note(base) + " – " + note(base + 12);
    q("#down").disabled = base <= 12;
    q("#up").disabled = base >= 108;
    let whites = 0;
    for (let i = 0; i < 13; i++) {
      const b = document.createElement("button"),
        black = names[i % 12].includes("♯");
      b.className = black ? "black" : "white";
      b.style.left = whites * 12.5 - (black ? 4 : 0) + "%";
      if (!black) whites++;
      b.textContent = letters[i].toUpperCase();
      b.title = note(base + i);
      b.setAttribute("aria-label", b.title);
      b.disabled = !zone(base + i);
      b.onpointerdown = (e) => {
        if (e.button !== 0) return;
        e.preventDefault();
        focusPlayer();
        b.setPointerCapture(e.pointerId);
        play(i, e.pointerId);
      };
      b.onlostpointercapture = (e) => release(e.pointerId);
      b.onclick = (e) => {
        if (e.detail === 0) play(i);
      };
      keys.append(b);
    }
  }
  function release(id) {
    const v = held.get(id);
    if (!v) return;
    held.delete(id);
    if (String(id).startsWith("m:")) {
      if (v.off) v.off();
      else fade(v);
      return;
    }
    const delay = Math.max(0, 320 - (performance.now() - v.time));
    timers.push(setTimeout(() => (v.off ? v.off() : fade(v)), delay));
  }
  function fade(v) {
    if (v.fade || !playing.has(v)) return;
    v.fade = setInterval(() => {
      if (v.a.volume < 0.012) {
        clearInterval(v.fade);
        v.a.pause();
        finish(v);
      } else v.a.volume *= 0.78;
    }, 22);
  }
  function finish(v) {
    playing.delete(v);
    clearInterval(v.fade);
    if (![...playing].some((x) => x.key === v.key))
      v.key?.classList.remove("lit");
  }
  function play(i, id, velocity = +vel.value) {
    if (!soundEnabled()) return instrumentReady();
    if (id !== undefined && phraseActive) stop();
    if (isSF) return noteSF(i, id, velocity);
    const n = base + i,
      z = zone(n, velocity);
    if (!z) return;
    pauseSample();
    round++;
    const [name, url] = bank.samples[z[0]],
      a = new Audio(url),
      key = keys.children[i];
    const v = {
      a,
      key,
      time: performance.now(),
      scale: (velocity / 127) ** 0.7 * 0.77,
    };
    a.preservesPitch = false;
    a.playbackRate = Math.max(0.25, Math.min(4, 2 ** ((n - z[1] + z[6]) / 12)));
    a.volume = (v.scale * level.value) / 100;
    if (playing.size >= 10) {
      const old = playing.values().next().value;
      old.a.pause();
      finish(old);
    }
    playing.add(v);
    key?.classList.add("lit");
    if (id !== undefined) held.set(id, v);
    voice.textContent = note(n) + "  /  " + name;
    a.onended = () => finish(v);
    a.play().catch((e) => {
      finish(v);
      if (e.name !== "AbortError")
        voice.textContent = "Unable to play " + name + " in this browser.";
    });
    if (!String(id).startsWith("m:"))
      timers.push(setTimeout(() => fade(v), id === undefined ? 1100 : 9000));
  }
  function phrase() {
    if (!soundEnabled()) return instrumentReady();
    stop();
    const notes = [0, 3, 7, 10, 12, 7, 3, 0].filter((i) => zone(base + i));
    if (!notes.length) {
      voice.textContent = "No samples here. Try another octave.";
      return;
    }
    phraseActive = true;
    timers.push(
      setTimeout(
        () => {
          phraseActive = false;
        },
        notes.length * 280 + 900,
      ),
    );
    notes.forEach((v, i) => {
      if (!i) play(v);
      else timers.push(setTimeout(() => play(v), i * 280));
    });
  }
  function open(name, el, bankData) {
    clearLive();
    isSF = false;
    setCover(el);
    dlg.classList.remove("sfmode");
    q("#bankFile").hidden = true;
    stop();
    base = 60;
    round = 0;
    bank = bankData;
    vel.value = 96;
    q("#instrument").textContent = name;
    patch.replaceChildren(
      ...Object.keys(bank.presets).map((n) => new Option(n, n)),
    );
    sample.replaceChildren(
      ...bank.samples.map(([n, url]) => new Option(n, url)),
    );
    preparePatches();
    raw.src = sample.value;
    raw.volume = level.value / 100;
    voice.textContent = "Choose a phrase or play a note.";
    draw();
    showPlayer();
    instrumentReady();
  }
  function instrumentReady() {
    voice.textContent = soundEnabled()
      ? "Ready. Play a note or try a phrase."
      : "Enable sound in the header, then try a phrase or a key.";
  }
  q("#riff").onclick = phrase;
  q("#silence").onclick = stop;
  q("#closePlay").onclick = () => dlg.close();
  dlg.onclose = () => {
    if (!dlg.open) clearLive();
  };
  for (const [id, d] of [
    ["#down", -12],
    ["#up", 12],
  ])
    q(id).onclick = () => {
      stop();
      base += d;
      draw();
    };
  patch.onchange = () => {
    stop();
    base = 60;
    round = 0;
    if (isSF) setProgram();
    else draw();
    instrumentReady();
  };
  sample.onchange = () => {
    stop();
    raw.src = sample.value;
    instrumentReady();
  };
  raw.onended = pauseSample;
  q("#samplePlay").onclick = async () => {
    if (!soundEnabled()) return instrumentReady();
    if (!raw.paused) return pauseSample();
    stop();
    raw.muted = false;
    raw.currentTime = 0;
    try {
      await raw.play();
      if (!raw.paused && soundEnabled())
        q("#samplePlay").textContent = "■ Stop sample";
    } catch (error) {
      if (error.name !== "AbortError")
        voice.textContent = "Unable to play this sample.";
    }
  };
  level.oninput = () => {
    live?.volume(level.value / 100);
    raw.volume = level.value / 100;
    for (const v of playing) v.a.volume = v.scale * raw.volume;
  };
  vel.oninput = () => {
    stop();
    draw();
    voice.textContent = "Velocity " + vel.value;
  };
  for (const slider of [level, vel])
    slider.addEventListener("pointerup", focusPlayer);
  document.addEventListener(
    "keydown",
    (e) => {
      if (!dlg.open || e.isComposing || e.ctrlKey || e.altKey || e.metaKey)
        return;
      if (e.target === query || e.target.isContentEditable) return;
      if (e.code === "Space" && e.target.closest("button,a")) return;
      if (
        e.target.matches?.("input,select,audio") &&
        [
          "ArrowLeft",
          "ArrowRight",
          "ArrowUp",
          "ArrowDown",
          "Space",
          "Enter",
        ].includes(e.code)
      )
        return;
      if (e.key === "PageUp" || e.key === "PageDown") {
        e.preventDefault();
        flip(e.key === "PageUp" ? -1 : 1);
        return;
      }
      if (/^[0-9]$/.test(e.key)) {
        e.preventDefault();
        if (!e.repeat && patch.length > 1)
          selectIndex(results[page * 10 + ((Number(e.key) + 9) % 10)]);
        return;
      }
      if (e.key === "ArrowRight" || e.key === "ArrowLeft") {
        e.preventDefault();
        if (patch.length) step(e.key === "ArrowRight" ? 1 : -1);
        return;
      }
      if (e.code === "Space") {
        e.preventDefault();
        stop();
        return;
      }
      const i = letters.indexOf(e.key.toLowerCase());
      if (i >= 0) {
        e.preventDefault();
        if (!e.repeat) play(i, e.code);
      }
    },
    true,
  );
  document.addEventListener("keyup", (e) => release(e.code));
  window.addEventListener("blur", () => {
    if (dlg.open) stop();
  });
  window.addEventListener("pagehide", stop);
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) stop();
  });
  return (el, name, path, bankData) => {
    const btn = document.createElement("button");
    btn.className = "listen";
    btn.textContent = "Open player";
    $(".coverPlay", el).onclick = btn.onclick = () =>
      bankData ? open(name, el, bankData) : openSF(el, name, path);
    $(".line", el).append(btn);
  };
})();
