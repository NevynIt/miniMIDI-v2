import { audio, output, onSilence, soundEnabled } from "./sound.js";
import { WorkletSynthesizer, Sequencer } from "spessasynth_lib";
import processorURL from "spessasynth_lib/dist/spessasynth_processor.min.js?url";
import { demos } from "./songs";
let processor;
async function loadWorklet(context) {
  processor ??= context.audioWorklet.addModule(processorURL);
  await context.resume();
  await processor;
}
export function compare() {
  const box = document.getElementById("compare");
  const find = (s) => box.querySelector(s),
    song = find("#song"),
    status = find("#abStatus"),
    seek = find("#timeline"),
    go = find("#abPlay"),
    selectors = [find("#bankA"), find("#bankB")],
    switches = [...box.querySelectorAll(".abSide")],
    tracks = [...demos];
  const names = new Map();
  let context,
    master,
    slots = [],
    chosen = 0,
    playing = false,
    loading = false,
    generation = 0,
    loaded = -1;
  function message(text) {
    status.textContent = text;
  }
  function clock(t) {
    return (
      Math.floor(t / 60) + ":" + String(Math.floor(t % 60)).padStart(2, "0")
    );
  }
  function inventory() {
    const prev = selectors.map((s) => s.value);
    selectors.forEach((s, i) => {
      s.replaceChildren(...Array.from(names.keys(), (n) => new Option(n, n)));
      s.value =
        [
          prev[i],
          ["GeneralUserGS.sf3", "TimGM6mb.sf2"][i],
          ...names.keys(),
        ].find((n) => names.has(n)) || "";
    });
    if (!prev[1] && selectors[1].value === selectors[0].value && names.size > 1)
      selectors[1].selectedIndex = selectors[0].selectedIndex === 0 ? 1 : 0;
    go.disabled = !names.size;
  }
  function highlight(i) {
    chosen = i;
    switches.forEach((button, j) =>
      button.setAttribute("aria-pressed", j === i),
    );
    slots.forEach((v, j) => {
      if (v)
        v.gain.gain.setTargetAtTime(
          i === j ? 1 : 0,
          context.currentTime,
          0.009,
        );
    });
    if (!loading && slots[i])
      message((soundEnabled() ? "Hearing " : "Muted · ") + selectors[i].value);
  }
  function dispose(v) {
    if (!v) return;
    v.seq.pause();
    v.gain.disconnect();
    v.synth.destroy();
  }
  function pause() {
    slots.forEach((v) => v?.seq.pause());
    playing = false;
    go.textContent = "▶ Play";
  }
  function stop() {
    generation++;
    pause();
    slots.forEach(dispose);
    slots = [];
    loaded = -1;
    loading = false;
    go.disabled = !names.size;
    seek.disabled = true;
    seek.value = 0;
    find("#time").textContent = "0:00 / 0:00";
    message(names.size ? "Stopped" : "Open a folder or choose SoundFonts");
  }
  function jump(t) {
    for (const v of slots) {
      v.seq.currentTime = t;
      if (!playing) v.seq.pause();
    }
  }
  function resume() {
    slots.forEach((v) => v.seq.play());
    playing = true;
    go.textContent = "Ⅱ Pause";
    highlight(chosen);
  }
  async function engine() {
    if (!context) {
      context = audio();
      master = context.createGain();
      master.gain.value = +find("#abVolume").value / 100;
      master.connect(output());
    }
    await loadWorklet(context);
  }
  async function prepare(i, bytes, t, token) {
    const name = selectors[i].value;
    if (slots[i]?.name !== name) {
      dispose(slots[i]);
      slots[i] = null;
      const file = names.get(name);
      const buffer = await file.arrayBuffer();
      if (token !== generation) return;
      const synth = new WorkletSynthesizer(context),
        gain = context.createGain();
      gain.gain.value = 0;
      gain.connect(master);
      synth.connect(gain);
      try {
        await synth.soundBankManager.addSoundBank(buffer, "card");
        await synth.isReady;
        if (token !== generation) {
          synth.destroy();
          gain.disconnect();
          return;
        }
        const seq = new Sequencer(synth, { skipToFirstNoteOn: false });
        slots[i] = { name, synth, gain, seq };
      } catch (e) {
        synth.destroy();
        gain.disconnect();
        throw e;
      }
    }
    const v = slots[i];
    v.gain.gain.cancelScheduledValues(context.currentTime);
    v.gain.gain.value = 0;
    await new Promise((ok, fail) => {
      const timer = setTimeout(
        () => fail(Error("Song loading timed out")),
        30000,
      );
      v.seq.eventHandler.addEvent("songChange", "ready" + token, () => {
        clearTimeout(timer);
        v.seq.eventHandler.removeEvent("songChange", "ready" + token);
        v.seq.pause();
        v.seq.loopCount = 0;
        ok();
      });
      v.seq.loadNewSongList([{ binary: bytes.slice(0), fileName: t.fileName }]);
    });
  }
  async function start(reset = false, autoplay = true) {
    if (!names.size || loading) return;
    const token = ++generation,
      pos = reset ? 0 : slots[0]?.seq.currentTime || 0;
    pause();
    loading = true;
    go.disabled = true;
    seek.disabled = true;
    message("Loading both banks…");
    try {
      await engine();
      if (token !== generation) return;
      const t = tracks[song.selectedIndex];
      const bytes = await t.read();
      if (token !== generation) return;
      await Promise.all([0, 1].map((i) => prepare(i, bytes, t, token)));
      if (token !== generation) return;
      loaded = song.selectedIndex;
      seek.max = slots[0].seq.duration;
      seek.disabled = false;
      loading = false;
      go.disabled = false;
      jump(Math.min(pos, +seek.max));
      if (autoplay) resume();
      else message("Ready");
    } catch (e) {
      if (token === generation) {
        stop();
        message("Could not load playback. Try smaller banks. " + e.message);
      }
    }
  }
  function change(reset) {
    const running = playing || loading;
    if (loading) stop();
    if (running || slots.length) start(reset, !reset && running);
  }
  go.onclick = () => {
    if (playing) pause();
    else if (loaded === song.selectedIndex && slots.length === 2) {
      context.resume();
      if (+seek.value >= +seek.max - 0.1) jump(0);
      resume();
    } else start(true);
  };
  find("#abStop").onclick = stop;
  switches.forEach((b, i) => (b.onclick = () => highlight(i)));
  selectors.forEach((s) => (s.onchange = () => change(false)));
  find("#abVolume").oninput = (e) => {
    if (master)
      master.gain.setTargetAtTime(
        e.target.value / 100,
        context.currentTime,
        0.01,
      );
  };
  seek.oninput = () => jump(+seek.value);
  setInterval(() => {
    if (!slots[0] || loading) return;
    const seq = slots[0].seq,
      t = seq.currentTime;
    if (Number.isFinite(t)) {
      seek.value = t;
      find("#time").textContent = clock(t) + " / " + clock(seq.duration);
      if (playing && seq.paused && t >= seq.duration - 0.25) pause();
    }
  }, 250);
  tracks.forEach((t) => song.add(new Option(t.name)));
  song.selectedIndex = 0;
  function credit() {
    find("#abCredit").textContent =
      tracks[song.selectedIndex].credits.split("\n")[0];
  }
  credit();
  song.onchange = () => {
    credit();
    change(true);
  };
  find("#pick").onchange = (e) => {
    stop();
    for (const f of e.target.files)
      if (/\.sf[23]$/i.test(f.name)) names.set(f.name, f);
    inventory();
    message(names.size + " banks available");
  };
  find("#pickRow").hidden = false;
  message("Open a folder or choose SoundFonts");
  function addSongs(files) {
    for (const f of files) {
      tracks.push({
        name: f.name,
        fileName: f.name,
        credits: "Local MIDI",
        read: () => f.arrayBuffer(),
      });
      song.add(new Option(f.name));
    }
  }
  find("#midi").onchange = (e) => addSongs(e.target.files);
  onSilence(() => {
    if (playing || loading || slots.length) stop();
  });
  window.addEventListener("pagehide", stop);
  return {
    stop,
    update(banks, songs) {
      stop();
      find("#pick").value = "";
      find("#midi").value = "";
      names.clear();
      for (const [path, f] of banks) names.set(path, f);
      tracks.length = demos.length;
      song.length = demos.length;
      song.selectedIndex = 0;
      credit();
      addSongs(songs);
      inventory();
      message(names.size + " banks available");
    },
  };
}
{
  const names = new Map();

  let context;
  async function engine() {
    if (!context) {
      context = audio();
    }
    await loadWorklet(context);
  }

  // Create the keyboard audio context on the first user gesture.
  window.instrumentEngine = {
    names,
    async load(name, file) {
      await engine();
      const bytes = await (async () => {
        if (file) return file.arrayBuffer();
        if (names.get(name)) return names.get(name).arrayBuffer();
        throw Error("Bank unavailable");
      })();
      const synth = new WorkletSynthesizer(context),
        gain = context.createGain();
      gain.connect(output());
      synth.connect(gain);
      try {
        const patches = new Promise((resolve) =>
          synth.eventHandler.addEvent("presetListChange", "patches", (list) => {
            if (list.length) resolve(list);
          }),
        );
        await synth.soundBankManager.addSoundBank(bytes, "keyboard");
        await synth.isReady;
        const available = synth.presetList.length
          ? synth.presetList
          : await patches;
        const list = available.filter(
          (p) =>
            !(
              p.isDrum &&
              /^User Drum Set [12]$/.test(p.name) &&
              [64, 65].includes(p.program)
            ),
        );
        let ch = 0;
        return {
          list,
          choose(p) {
            synth.stopAll(true);
            ch = p.isDrum ? 9 : 0;
            synth.controllerChange(ch, 0, p.bankMSB);
            synth.controllerChange(ch, 32, p.bankLSB);
            synth.programChange(ch, p.program);
          },
          volume(x) {
            gain.gain.setTargetAtTime(x, context.currentTime, 0.01);
          },
          on(n, v) {
            synth.noteOn(ch, n, v);
          },
          off(n) {
            synth.noteOff(ch, n);
          },
          stop() {
            synth.stopAll(true);
          },
          destroy() {
            gain.disconnect();
            synth.destroy();
          },
        };
      } catch (e) {
        gain.disconnect();
        synth.destroy();
        throw e;
      }
    },
  };
}
