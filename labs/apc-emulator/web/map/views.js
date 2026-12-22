// R68 keeps the R31 page factories intact. Only the shared controls and
// the additional pad layouts live here. Array order faces the player.
(() => {
  "use strict";
  const list = (n, fn) => Array.from({ length: n }, (_, i) => fn(i));
  const names = [
    "Patchbay",
    "Steps",
    "Lanes",
    "Patterns",
    "Mixer",
    "Sends",
    "Drums",
    "Files",
    "Voice",
    "Space",
  ];
  const modes = ["Clip Stop", "Solo", "Mute", "Rec Arm", "Select"];
  const banks = ["Volume", "Pan", "Send", "Device"];
  const kits = ["Pocket", "Low", "Disco", "Brush", "Bright", "Deep", "Dust", "Ping"];
  const drums = ["Kick", "Clap", "Hat", "Rim", "Tom", "Bell", "Wood", "Crash"];
  const colors = [36, 56, 28, 12, 8, 44, 32, 52];
  const pad = (label, color, press, mode = 150, tip = label) => ({ label, tip, color, mode, press });
  const knob = (label, value, turn) => ({ label, value, turn });
  const clamp = (n, max = 127) => Math.min(max, Math.max(0, n));
  const two = (i) => String(i + 1).padStart(2, "0");
  const title = (i) => names[i] || "Test " + two(i);

  function chooser(ui) {
    return list(40, (i) => {
      const selected = i === ui.candidate,
        current = i === ui.page,
        available = i < ui.count;
      const label = available ? names[i] || two(i) : "";
      return pad(
        label,
        selected ? (available ? 3 : 8) : current ? 28 : !available ? 0 : names[i] ? 36 : 48,
        null,
        !selected && !current && !names[i] ? 146 : 150,
        two(i) + " · " + (available ? title(i) : "Free") + (current ? " · current" : "")
      );
    });
  }
  function rhythm(ctx) {
    const { ui } = ctx;
    const pads = list(40, (i) => {
      if (i < 8)
        return pad(
          kits[i],
          ui.kit === i ? 28 : 36,
          () => {
            ui.kit = i;
            ctx.say("Kit · " + kits[i]);
          },
          ui.kit === i ? 150 : 146
        );
      const { voice, velocity } = ctx.strike(i);
      return pad(
        drums[voice] + "\n" + velocity,
        colors[voice],
        () => {
          ctx.send({ type: "hit", kit: ui.kit, voice, velocity }, drums[voice] + " · " + velocity);
        },
        { 32: 145, 64: 147, 96: 149, 127: 150 }[velocity],
        drums[voice] + " at velocity " + velocity
      );
    });
    return {
      pads,
      lead: "Kit · " + kits[ui.kit],
      help: "Choose a kit on top. Each colored square plays one sound. Start at the lower left for the softest hit. The upper right is loudest.",
    };
  }
  function voice(ctx) {
    const { state: s } = ctx;
    const tone = (i, v) =>
      ctx.send({ type: "tone", index: i, value: v }, s.strips[i].name + " tone · " + v);
    const pads = list(32, (i) => {
      const index = i >> 3,
        value = Math.round(((i % 8) * 127) / 7);
      return pad(
        s.strips[index].name + "\n" + value,
        colors[index],
        () => {
          tone(index, value);
        },
        value <= s.tones[index] ? 150 : 145
      );
    });
    for (let i = 0; i < 8; i++) {
      const index = i % 4;
      const reset = i >= 4;
      pads.push(
        pad(
          (reset ? "Reset" : "Hear") + "\n" + s.strips[index].name,
          reset ? 8 : 28,
          () => {
            if (reset) tone(index, index === 0 ? 34 : 80);
            else
              ctx.send(
                { type: "route", row: 0, col: index, on: !s.routes[0][index] },
                "Keys → " + s.strips[index].name
              );
          },
          reset || s.routes[0][index] ? 150 : 145
        )
      );
    }
    const knobs = list(4, (i) =>
      knob(s.strips[i].name, s.tones[i], (d) => tone(i, clamp(s.tones[i] + d)))
    );
    return {
      pads,
      knobs,
      lead: "Instrument tone",
      help: "Hold a piano note. Row 2 changes Pluck. K1–4 fine-tune the four tones. Hear routes the keys to a voice. Reset restores its tone.",
    };
  }
  function space(ctx) {
    const { state: s } = ctx;
    const knobs = [ctx.level(5), ctx.level(6)];
    const pads = list(40, (i) => {
      const bus = Math.floor(i / 16),
        col = i % 8;
      if (i >= 32) {
        const column = i % 4,
          index = 5 + (i < 36 ? 0 : 1);
        const row = s.strips[index];
        return pad(
          (i < 36 ? "A " : "B ") + ["Off", "Echo", "Room", "Mute"][column],
          column === 3 ? 4 : [8, 36, 48][column],
          () => {
            if (column === 3) ctx.strip(index, { mute: !row.mute });
            else
              ctx.send(
                { type: "effect", index: index - 5, value: column },
                "Return " + (index === 5 ? "A" : "B") + " · " + ["Off", "Echo", "Room"][column]
              );
          },
          (column === 3 ? row.mute : s.fx[index - 5] === column) ? 150 : 145
        );
      }
      if (i % 16 < 8) {
        const value = Math.round((col * 127) / 7);
        return pad(
          (bus ? "B " : "A ") + value,
          bus ? 48 : 36,
          () => ctx.strip(bus + 5, { level: value }),
          value <= s.strips[bus + 5].level ? 150 : 145
        );
      }
      const ch = s.strips[col],
        flag = bus ? 8 : 4;
      if (!(ch.available & flag)) return pad("", 0);
      return pad(
        ch.name + "\n→ " + (bus ? "B" : "A"),
        28,
        () => ctx.strip(col, { routes: ch.routes ^ flag }),
        ch.routes & flag ? 150 : 145
      );
    });
    return {
      pads,
      knobs,
      lead: "Effect returns",
      help: "Rows 1 and 3 set A and B levels. The rows below route each source. Choose Off, Echo, Room or Mute for each return at the bottom.",
    };
  }
  function build(files) {
    const base = [
      ApcPages.patch,
      ApcPages.steps,
      ApcPages.lanes,
      ApcPages.patterns,
      ApcPages.mixer,
      ApcPages.sends,
    ].map((fn) => fn());
    const descriptions = [
      "Tap a crossing to route a source. Shift + ▲ or ▼ chooses the first or second set of five inputs.",
      "Hold a step and play a note to set its pitch. K1–4 edit pitch, velocity, gate and chance.",
      "Toggle a step in one of four lanes. The beat group follows playback. Browse when stopped, switch tracks or mute a lane.",
      "Tap a clip to launch it. Hold Shift for rows 5–8. The bottom row launches a scene across all tracks.",
      "Tap a level in each strip. Mute below. Shift + Pan assigns the encoders. K8 always changes Main.",
      "Toggle left, right, Echo and Room routes per strip. The bottom row mutes a strip.",
    ];
    return (ctx) => {
      const { ui } = ctx;
      if (ui.selecting) return { pads: chooser(ui) };
      if (ui.page < 6) {
        const view = base[ui.page].draw(ctx);
        view.help = descriptions[ui.page];
        if (ui.page === 3)
          view.tracks.forEach((b, i) => {
            view.pads[32 + i] = pad(b.label, 12, b.press, b.lit ? 150 : 146, b.tip);
          });
        return view;
      }
      if (ui.page === 6) return rhythm(ctx);
      if (ui.page === 7) return files.draw(ctx);
      if (ui.page === 8) return voice(ctx);
      if (ui.page === 9) return space(ctx);
      return {
        lead: title(ui.page),
        pads: list(40, (i) => pad(i === ui.page ? two(i) : "", i === ui.page ? 28 : 0)),
        help: "This is a position test. The selected cell stays green. Use Shift + ◀ to go back.",
      };
    };
  }
  globalThis.MapViews = { names, title, two, modes, banks, kits, drums, build, knob, clamp, list };
})();
