// Rebuild the reference index with mMedia's actual XML and SF2 readers.
// A fresh offline browser provides DOMParser. All inputs are generated here.
import { chromium } from "@playwright/test";
import { readFileSync, writeFileSync } from "node:fs";
import { strict as assert } from "node:assert";
import { fingerprint } from "../src/indexer.js";
import { kit, originals } from "./originals.js";
import manifest from "./manifest.json" with { type: "json" };

const update = process.argv[2] === "--update";
const files = originals();
const browser = await chromium.launch({
  channel: process.env.BROWSER_CHANNEL || undefined,
});
try {
  const page = await browser.newPage({ offline: true });
  const result = await page.evaluate(
    async ({ indexer, sources, programs }) => {
      const { prepare, palette } = await import(indexer);
      const files = new Map(
        sources.map(([p, b]) => [
          p,
          new File([Uint8Array.from(atob(b), (c) => c.charCodeAt(0))], p),
        ]),
      );
      const inputs = await Promise.all(
        programs.map((p) => prepare(files, p.source)),
      );
      const set = palette(inputs);
      return {
        warnings: inputs.flatMap((p) => p.warnings),
        names: set.presets.map(({ bank, program, title }) => [
          bank,
          program,
          title,
        ]),
        bytes: [...set.bytes],
      };
    },
    {
      indexer:
        "data:text/javascript;base64," +
        readFileSync("src/indexer.js").toString("base64"),
      sources: Object.entries(files).map(([p, b]) => [
        p,
        Buffer.from(b).toString("base64"),
      ]),
      programs: manifest.programs,
    },
  );
  assert.deepEqual(result.warnings, []);
  assert.deepEqual(
    result.names,
    manifest.programs.map((p) => [p.bank, p.program, p.name]),
  );
  files[manifest.index] = Uint8Array.from(result.bytes);
} finally {
  await browser.close();
}
for (const path of [
  manifest.setup,
  manifest.song.path,
  manifest.song.reference,
])
  files[path] = readFileSync("r46/" + path);
files[manifest.license] = readFileSync("LICENSE");
const listing = [];
for (const [path, bytes] of Object.entries(files)) {
  const crc = await fingerprint(new Blob([bytes]));
  listing.push({
    path,
    bytes: bytes.length,
    crc32: crc.toString(16).padStart(8, "0"),
  });
}
if (update) {
  manifest.files = listing;
  manifest.kit.pads = kit;
  writeFileSync("r46/set.mmi", files[manifest.index]);
  writeFileSync("r46/manifest.json", JSON.stringify(manifest, null, 2) + "\n");
} else {
  assert.deepEqual(kit, manifest.kit.pads);
  assert.deepEqual(listing, manifest.files);
  assert.deepEqual(
    files[manifest.index],
    new Uint8Array(readFileSync("r46/set.mmi")),
  );
}
console.log(
  "MMI1",
  files[manifest.index].length,
  "bytes ·",
  listing.length,
  "payloads · SF2 and both presets indexed in Chromium",
);
