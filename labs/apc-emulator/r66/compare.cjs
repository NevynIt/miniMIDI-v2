// Optional read-only check against Object Store's published R65 replay.
// Compare logical changes. R65 counts sector writes, R66 counts confirmed saves.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const cards = fs
  .readFileSync(0, "utf8")
  .trim()
  .split(/\r?\n/)
  .map((s) => JSON.parse(s));
const steps = require("../web/surfaces/r66.json").cases[0].checkpoints;
const pairs = [
  // R66 checkpoint and R65 line, both numbered from one
  [1, 3, "boot", "ok"],
  [5, 4, "preview", "new"],
  [6, 7, "save", "ok"],
  [7, 9, "preview", "replace"],
  [9, 21, "replace", "ok"],
  [10, 25, "boot", "ok"],
];
for (const [step, line, op, status] of pairs) {
  const panel = steps[step - 1],
    card = cards[line - 1];
  assert.deepEqual([card.op, card.status], [op, status]);
  if (op === "preview") {
    assert.equal(panel.draft, card.name);
    assert.equal(panel.mode, status === "new" ? "save" : "replace");
    assert.equal(card.writes, 0);
  }
  assert.equal(panel.boot, card.boot);
  const shared = panel.entries.filter(([name]) => name === "NIGHT 8" || name === "JAZZ 90");
  assert.deepEqual(Object.fromEntries(shared), card.files);
}
console.log("R65 and R66 agree at six shared checkpoints on name, revision and boot selection.");
