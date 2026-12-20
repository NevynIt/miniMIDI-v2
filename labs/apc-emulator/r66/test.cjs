const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const { spawnSync } = require("node:child_process");
const { start, ports, intervalMs } = require("./runner.cjs");
const eq = assert.deepEqual;
const trace = { commands: [], frames: [] };
const fresh = () => start(trace);
const replay = {
  format: "miniMIDI-R66-v1",
  source: "Synthetic APC Key 25 mk2 input for R61. No recordings.",
  init: "Each case starts a fresh silent R31 session and the R66 RAM catalog. atMs is relative to that case. Apply the packet, advance 30 blocks, then compare any checkpoint with after equal to the packet count.",
  ports,
  sampleRateHz: 48000,
  framesPerBlock: 64,
  intervalMs,
  output:
    "feedback is the current [status,note,value] for pads and track buttons on the feedback port. keybedActions are [portId,status,noteOrCC,value]. Each directory entry is [name,revision].",
  cases: [],
};
function saveCase(name, r) {
  eq(r.launches(), 0);
  eq(r.session.read().dropped, 0);
  replay.cases.push({ name, events: r.events, checkpoints: r.checkpoints, keybedActions: r.keys() });
  r.surface.dispose();
}

// Facing the APC. Expected labels come directly from the B6 table.
const table = ["ABCDE123", "FGHIJ456", "KLMNO789", "PQRST!0<", "UVWXYZ >"];
const labels = table.flatMap((row) =>
  [...row].map((c) => ({ "!": "ESC", "<": "DEL", ">": "OK", " ": "Space" })[c] || c)
);
const note = (i) => (4 - Math.floor(i / 8)) * 8 + (i % 8);
function type(r, word) {
  for (const c of word) {
    const i = table.join("").indexOf(c);
    assert.ok(i >= 0);
    r.tap(note(i));
  }
}
function shortcut(r, shiftFirst = false) {
  r.down(98);
  r.down(71);
  if (shiftFirst) {
    r.up(98);
    r.up(71);
  } else {
    r.up(71);
    r.up(98);
  }
}
function edit(r) {
  shortcut(r);
  r.tap(32);
  eq(r.state().mode, "edit");
}
const jazz = [28, 32, 5, 5, 6, 23, 37, 15, 14];

async function performance() {
  const r = await fresh(),
    f = r.state;
  r.tap(84, 91);
  assert.ok(r.session.read().playing);
  const position = r.session.read().step;
  r.down(71, 0);
  r.cc(64, 127, 0);
  shortcut(r, true);
  eq(f().mode, "browse");
  r.check("Hold B4 and sustain. Shift up first opens Files on Patterns.");
  r.tap(32);
  eq(
    r.surface.view().pads.map((p) => p.label),
    labels
  );
  r.check("Save As. All 40 pads and track lights.", true);
  r.tap(...jazz.slice(0, 7));
  eq(f().draft, "JAZZ 91");
  r.check("Enter JAZZ 91");
  r.tap(15, 14);
  eq(f().lines[1], "JAZZ 90");
  eq(f().cursor, 7);
  r.check("DEL then 0");
  r.cc(48, 127);
  eq(f().cursor, 6);
  r.cc(48, 1);
  eq(f().cursor, 7);
  r.cc(55, 1);
  eq(r.session.read().strips[7].level, 89);
  r.tap(7);
  eq([f().mode, f().writes], ["save", 0]);
  r.check("OK previews. Require a separate Track 1.", true);
  r.down(64);
  eq(f().writes, 0);
  r.up(64);
  eq(f().entries[3], { name: "JAZZ 90", revision: 1, bpm: 112, main: 89 });
  eq([f().writes, f().marks, f().boot], [1, 0, 0]);
  r.check("Release Track 1. Boot stays NIGHT 8.");
  r.tap(32, ...jazz, 7);
  eq([f().mode, f().confirm, f().lines[1]], ["replace", 65, "JAZZ 90"]);
  r.tap(64, 7);
  eq(f().writes, 1);
  r.check("Duplicate. Track 1 and another OK have no effect.", true);
  r.tap(13);
  eq([f().mode, f().draft], ["edit", "JAZZ 90"]);
  r.check("ESC keeps the editable draft.");
  r.tap(7, 65);
  eq([f().writes, f().entries[3].revision, f().boot], [2, 2, 0]);
  r.check("Recheck then Track 2 replaces the original.");
  r.tap(39, 13);
  eq(f().marks, 0);
  r.tap(39, 66);
  eq([f().marks, f().boot, f().writes], [1, 3, 2]);
  r.check("Use at boot is a separate choice. Cancel once, then Track 3.");
  shortcut(r);
  r.up(71, 0);
  r.cc(64, 0, 0);
  eq(r.keys(), [
    [0, 144, 71, 100],
    [0, 176, 64, 127],
    [0, 128, 71, 0],
    [0, 176, 64, 0],
  ]);
  const s = r.session.read();
  assert.ok(s.playing && (s.step !== position || s.bar > 0));
  eq(s.sent[0], 4);
  r.tap(91);
  r.check("Track 8 up first closes Files. Release keys and stop.");
  saveCase("Patterns · JAZZ 90, duplicate, boot", r);
}

async function pages() {
  for (const [i, title] of ["Patchbay", "Steps", "Patterns", "Mixer", "Sends", "Lanes"].entries()) {
    for (const shiftFirst of [true, false]) {
      const r = await fresh();
      if (i === 5) {
        r.down(98);
        r.tap(83);
        r.up(98);
      } else r.tap(82 + i);
      const page = () => r.surface.view().titles[r.surface.view().index];
      eq(page(), title);
      r.down(71, 0);
      shortcut(r, shiftFirst);
      eq(r.state().mode, "browse");
      r.check("Open with B4 held");
      r.tap(32, 28, 32, 13);
      eq([r.state().mode, r.state().draft, r.state().writes], ["browse", "", 0]);
      r.check("Cancel JA");
      shortcut(r, shiftFirst);
      eq(r.state().mode, "closed");
      eq(page(), title);
      r.up(71, 0);
      eq(r.keys(), [
        [0, 144, 71, 100],
        [0, 128, 71, 0],
      ]);
      eq(r.actions.length, 2);
      r.check("Back on original page with B4 released");
      saveCase(title + " · " + (shiftFirst ? "Shift" : "Track 8") + " released first", r);
    }
  }
}

async function wholeKeypad() {
  const r = await fresh();
  r.tap(84);
  edit(r);
  const seen = new Set();
  for (let i = 0; i < 40; i++) {
    const n = note(i);
    seen.add(n);
    const c = table.join("")[i];
    if (c === "!") {
      r.tap(n);
      eq(r.state().mode, "browse");
      r.tap(32);
    } else if (c === "<") {
      r.tap(32, n);
      eq(r.state().draft, "");
    } else if (c === ">") {
      r.tap(32, n);
      eq(r.state().mode, "save");
      r.tap(13, 15);
    } else {
      r.tap(n);
      eq(r.state().draft, c);
      r.tap(15);
      eq(r.state().draft, "");
    }
    if (i % 8 === 7) r.check("Read row " + (1 + (i >> 3)) + " and undo each input");
  }
  eq(seen.size, 40);
  r.tap(13, 13);
  eq([r.state().mode, r.state().writes, r.actions.length], ["closed", 0, 0]);
  r.check("Exit twice without saving");
  saveCase("All pads in physical reading order", r);
}

async function cancelAndGuards() {
  const r = await fresh(),
    f = r.state;
  r.tap(84);
  edit(r);
  r.down(28);
  r.down(28);
  r.send(1, [144, 28, 0]);
  eq(f().draft, "J");
  r.down(64);
  r.tap(7);
  r.down(64);
  r.up(64);
  eq(f().writes, 0);
  r.tap(13);
  r.down(7);
  r.down(64);
  r.up(7);
  r.up(64);
  eq([f().mode, f().writes], ["save", 0]);
  r.check("Pre-held or overlapping Track 1 cannot save");
  r.down(64);
  r.tap(13);
  r.up(64);
  eq([f().mode, f().draft, f().writes], ["edit", "J", 0]);
  r.tap(7);
  r.down(64);
  r.tap(85);
  r.up(64);
  eq([f().mode, f().writes], ["closed", 0]);
  r.check("Page change while holding Track 1 cancels");
  edit(r);
  type(r, "ECHO 5");
  r.tap(7);
  eq([f().mode, f().lines[1]], ["replace", "Echo 5"]);
  r.down(65);
  shortcut(r);
  r.up(65);
  eq(f().entries[2].revision, 1);
  r.check("Closing Files aborts Track 2 and preserves Echo 5");
  saveCase("Held confirmation, cancellation and navigation", r);

  for (const why of ["lost", "rebind", "pointercancel", "panic", "media"]) {
    const c = await fresh();
    c.down(71, 0);
    c.cc(64, 127, 0);
    edit(c);
    c.tap(28, 7);
    c.down(64);
    eq(c.state().pending, 64);
    if (why === "lost") c.surface.release();
    else if (why === "rebind") c.surface.rebind(ports);
    else if (why === "pointercancel") c.surface.cancelPad(64);
    else if (why === "media") {
      c.session.files.card(false);
      c.session.files.card(true);
    } else {
      c.down(98);
      c.tap(81);
      c.up(98);
      assert.ok(c.session.read().panic);
    }
    c.up(64);
    c.up(71, 0);
    c.cc(64, 0, 0);
    eq([c.state().writes, c.state().pending, c.launches()], [0, 0, 0], why);
    eq(c.keys().filter((k) => k[1] === 128).length, 1);
    c.surface.dispose();
  }
}

async function namesAndMedia() {
  const r = await fresh(),
    f = r.state;
  edit(r);
  r.tap(7);
  eq(f().lines[2], "ENTER A NAME");
  type(r, " A");
  r.tap(7);
  eq(f().lines[2], "NO OUTER SPACES");
  r.cc(48, 126);
  r.tap(15);
  eq(f().draft, " A");
  r.cc(48, 1);
  r.tap(15);
  eq(f().draft, "A");
  r.tap(33, 34);
  eq(f().draft, "BCA");
  r.cc(48, 63);
  r.tap(6, 7);
  eq(f().lines[2], "NO OUTER SPACES");
  for (const word of ["CON", "PRN", "AUX", "NUL", "COM1", "LPT9"]) {
    r.tap(13, 32);
    type(r, word);
    r.tap(7);
    eq(f().lines[2], "RESERVED NAME");
  }
  r.tap(13, 32);
  type(r, "ABCDEFGHIJKLMNOPQRSTUVWX");
  eq(f().draft.length, 24);
  r.tap(5);
  eq(f().lines[2], "24 CHARACTERS MAX");
  eq(f().draft, "ABCDEFGHIJKLMNOPQRSTUVWX");
  r.cc(48, 124);
  r.tap(15, 12);
  eq(f().draft, "ABCDEFGHIJKLMNOPQRSTUVWX");
  r.tap(7);
  eq(f().lines[1], f().draft);
  r.session.files.card(false);
  r.tap(64, 7);
  eq([f().writes, f().mode, f().lines[2]], [0, "edit", "NO CARD"]);
  r.session.files.card(true);
  r.session.files.fail(true);
  r.tap(7, 64);
  eq(
    [f().mode, f().writes, f().draft, f().lines[2]],
    ["edit", 0, "ABCDEFGHIJKLMNOPQRSTUVWX", "SAVE FAILED - RETRY"]
  );
  r.tap(7, 64);
  eq(f().writes, 1);
  r.cc(48, 127);
  eq(f().selected, 2);
  eq(f().lines[1], "Echo 5");
  r.tap(32);
  type(r, "ECHO 5");
  r.tap(7, 65);
  eq([f().entries[2].name, f().entries[2].revision, f().entries[1].name], ["Echo 5", 2, "B-SIDE"]);
  for (let i = 0; i < 8; i++) {
    r.tap(32, 32 + i, 7, 64);
  }
  eq(f().entries.length, 12);
  for (let i = 0; i < 12; i++) {
    r.tap(i < 8 ? i + 24 : i + 8);
    eq(f().selected, i);
  }
  r.tap(32, 28, 7);
  eq(f().lines[2], "DIRECTORY FULL");
  r.tap(15, 32, 7, 65);
  eq([f().entries.length, f().entries[4].revision], [12, 2]);
  r.tap(39);
  r.session.files.fail(true);
  r.tap(66);
  eq([f().marks, f().boot, f().mode], [0, 0, "browse"]);
  eq(r.launches(), 0);
  r.surface.dispose();
}

async function ownership() {
  const a = await fresh(),
    b = await start();
  a.tap(84, 71);
  eq(a.launches(), 1); // unmodified Track 8 keeps its R31 role
  a.down(98);
  a.down(71);
  a.down(71);
  a.send(1, [144, 71, 0]);
  a.up(98);
  eq(a.state().mode, "browse");
  a.tap(32, 32, 7, 64);
  eq([a.state().writes, a.launches(), b.state().writes, b.state().mode], [1, 1, 0, "closed"]);
  a.surface.dispose();
  b.surface.dispose();

  const r = await fresh();
  r.tap(83);
  r.down(24); // hold step 1 before opening Files
  r.down(71, 0); // captured by Steps
  const actions = r.actions.length;
  shortcut(r);
  r.tap(32);
  r.up(24);
  r.up(71, 0);
  eq(r.keys(), []);
  eq(r.actions.length, actions);
  eq(r.state().draft, "");
  r.down(28);
  shortcut(r);
  r.up(28);
  eq(r.actions.length, actions);
  eq(r.state().writes, 0);
  r.surface.dispose();
}

function native() {
  const result = spawnSync(path.resolve(__dirname, "../build/r66/native"), [], {
    input: trace.commands.join("\n") + "\n",
    maxBuffer: 16 * 1024 * 1024,
  });
  assert.ifError(result.error);
  assert.equal(result.status, 0, result.stderr.toString());
  assert.ok(trace.frames.length / 2 > 600, "Trace missed editor commands");
  const expected = Buffer.concat(trace.frames);
  assert.ok(expected.equals(result.stdout), "native fields or pixels diverged from WASM");
  console.log(
    "Native ASan/UBSan and WASM matched all 13 fields and 1024 OLED bytes after " +
      trace.frames.length / 2 +
      " commands."
  );
}
(async () => {
  await performance();
  await pages();
  await wholeKeypad();
  await cancelAndGuards();
  await namesAndMedia();
  await ownership();
  native();
  const file = path.resolve(__dirname, "../web/surfaces/r66.json");
  const flat = (data) => data.map((item) => "        " + JSON.stringify(item)).join(",\n");
  const content =
    JSON.stringify({ ...replay, cases: [] }, null, 2).replace(
      '"cases": []',
      '"cases": [\n' +
        replay.cases
          .map(
            (item) =>
              '    {\n      "name": ' +
              JSON.stringify(item.name) +
              ',\n      "events": [\n' +
              flat(item.events) +
              '\n      ],\n      "checkpoints": [\n' +
              flat(item.checkpoints) +
              '\n      ],\n      "keybedActions": ' +
              JSON.stringify(item.keybedActions) +
              "\n    }"
          )
          .join(",\n") +
        "\n  ]"
    ) + "\n";
  if (process.argv[2] === "--write") fs.writeFileSync(file, content);
  else
    assert.ok(
      fs.readFileSync(file, "utf8") === content,
      "Published replay differs. Inspect before regenerating with node r66/test.cjs --write"
    );
  console.log(
    "Passed 6 pages × 2 orders, 40 pads, held B4, sustain, K1/K8, duplicate names, confirmations, cancellation, limits, fault recovery and instance isolation."
  );
})().catch((e) => {
  console.error(e);
  process.exitCode = 1;
});
