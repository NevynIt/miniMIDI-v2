import { readFileSync } from "node:fs";
import assert from "node:assert/strict";
import { render } from "./reference.mjs";
const lines = readFileSync(
  new URL("../r142/vectors.txt", import.meta.url),
  "utf8",
)
  .trim()
  .split("\n")
  .slice(1);
assert.equal(lines.length, 150);
for (const [i, row] of lines.entries()) {
  const [, mode, n, , , , , , , , crc] = row.split(" ");
  const { pcm } = render(Math.floor(i / 25), +mode, +mode === 3 ? 1 : +n, crc);
  assert(
    pcm.every((x) => x.some(Boolean)),
    row,
  );
}
assert.throws(() => render(0, 0, 1, "00000000"));
console.log(
  "All 150 four-second stereo PCM checksums match. Incorrect reference rejected.",
);
