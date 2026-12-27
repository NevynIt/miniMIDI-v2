import { readdirSync, readFileSync } from "node:fs";
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { banks } from "./r98/pack.mjs";

// Only these two complete, regenerated MIT banks are release assets. No
// general binary allow-list and no recorded or rendered preview audio.
const originals = new Map(
  banks().map(({ path, data }) => ["./r98/" + path, data]),
);
function inspect(dir) {
  for (const f of readdirSync(dir, { withFileTypes: true })) {
    if (
      ["node_modules", ".git", "test-results", "playwright-report"].includes(
        f.name,
      )
    )
      continue;
    const path = dir + "/" + f.name;
    assert(!f.isSymbolicLink(), path);
    if (f.isDirectory()) {
      inspect(path);
      continue;
    }
    // Optional live download. Keep the extension guard for every other ZIP
    // and reject any bytes outside the checked public release.
    if (path === "./dist/R115.zip") {
      const release = JSON.parse(readFileSync("r115/results/checks.json"));
      const actual = createHash("sha256")
        .update(readFileSync(path))
        .digest("hex");
      assert.equal(actual, release.archiveSha256, path);
      continue;
    }
    if (originals.has(path)) {
      assert(readFileSync(path).equals(originals.get(path)), path);
      originals.delete(path);
      continue;
    }
    // R46 contains a sequencer score and an index, never recorded audio.
    if (path === "./r46/set.mmi" || path === "./r46/song.sqc") {
      const file = readFileSync(path);
      assert(file.length < 16384);
      assert.equal(
        file.toString("ascii", 0, 4),
        path.endsWith(".mmi") ? "MMI1" : "SQC1",
      );
      continue;
    }
    assert(
      /^\.\/r46\/(score\.cpp|replay\.cpp|check\.sh|check\.lua|setup\.lua)$/.test(
        path,
      ) ||
        /^\.\/r90\/((card|controls|replay)\.cpp|(check|compile|card|native|link)\.sh|size\.py|setup\.lua|results\/links\.csv)$/.test(
          path,
        ) ||
        /^\.\/r272\/((library|test|demo)\.c|library\.h|check\.sh|fixture\.py)$/.test(path) ||
        /^\.\/r263\/((catalog|test|demo)\.c|catalog\.h|check\.sh|fixture\.py)$/.test(path) ||
        /^\.\/r241\/((media|test|probe)\.cpp|media\.hpp|(check|wasm)\.sh)$/.test(path) ||
        /^\.\/r193\/(kit|verify)\.py$/.test(path) ||
        /^\.\/r189\/(rhythm|verify)\.py$/.test(path) ||
        /^\.\/r179\/((blocks|driver|medium)\.hpp|footprint\.cpp|(live|test)\.inc|(inject|pack)\.py|(run|stage|verify)\.sh|Exchange179\.java)$/.test(path) ||
        /^\.\/r183\/((check|main)\.cpp|(card|concert|console|media|rig)\.hpp|media\.S\.in|(build|prepare|emu|test|verify)\.sh|(audit|emulate|instrument|snapshot)\.py)$/.test(path) ||
        /^\.\/r165\/((check|main)\.cpp|(card|concert|console|media|rig)\.hpp|media\.S\.in|(build|prepare|stage|test|verify)\.sh|(audit|emulate|instrument|snapshot)\.py)$/.test(path) ||
        /^\.\/r146\/((panel|board|bus|host)\.cpp|api\.hpp|link\.pio|board\.cmake|build\.sh|(adapt|studio146)\.py)$/.test(path) ||
        /^\.\/r139\/((player|check|reference)\.cpp|(check|build|wasm)\.sh|(adapt|results)\.py)$/.test(path) ||
        /^\.\/r142\/((web|test|card|link|generate|vectors|selected)\.cpp|(bank|card|host|instrument|loop|manifest|play|prepare|score|taps)\.hpp|(board|check|link|wasm)\.sh|stack\.py)$/.test(path) ||
        /^\.\/r134\/((adapter|fatfs|reader|rehearsal|soundfont|decent|audio)\.hpp|(example|test|web|fat)\.cpp|(check|wasm)\.sh|fat\.py)$/.test(path) ||
        /^\.\/r115\/(alpha\.cpp|(engines|build)\.sh)$/.test(path) ||
        /^\.\/r98\/(mmb1\.hpp|(example|check|web)\.cpp|(check|wasm)\.sh)$/.test(
          path,
        ) ||
        /\.(js|ts|mjs|json|txt|css|html|md|yml)$|\/LICENSE$|\/\.git(ignore|attributes)$|\/(public|dist)\/soundfonts-[012]\.png$/i.test(
          path,
        ),
      "Review unexpected asset " + path,
    );
  }
}
inspect(".");
assert.equal(originals.size, 0, "Missing generated R98 bank");
assert(readFileSync("r98/stage/LICENSE.TXT").equals(readFileSync("LICENSE")));
const data = JSON.parse(readFileSync("src/catalog.json"));
assert.equal(new Set(data.map((d) => d.path)).size, data.length);
for (const d of data)
  assert(d.name && d.credit && new URL(d.source).protocol === "https:");

const sheets = ["soundfonts-0.png", "soundfonts-1.png", "soundfonts-2.png"];
assert.deepEqual(readdirSync("public").sort(), ["credits.txt", ...sheets]);
const guide = readFileSync("docs/CATALOG.md", "utf8");
const tiles = new Set();
for (const d of data) {
  assert(
    guide.includes(
      `[${d.name}](${d.source}) — ${d.credit} · ${d.via} · ${d.path}`,
    ),
    d.path,
  );
  if (d.tile) {
    const [sheet, x, y] = d.tile;
    assert(sheets[sheet] && x >= 0 && x <= 100 && y >= 0 && y <= 100);
    tiles.add(d.tile.join(","));
  }
}
assert.equal(tiles.size, 75);

if (process.argv.includes("--built")) {
  const assets = readdirSync("dist/assets").sort();
  const refresh = "Run npm run snapshot to refresh the offline gallery build";
  assert.deepEqual(readdirSync("artifacts/assets").sort(), assets, refresh);
  for (const file of ["index.html", ...assets.map((f) => "assets/" + f)]) {
    assert(
      readFileSync("artifacts/" + file).equals(readFileSync("dist/" + file)),
      refresh,
    );
  }
  for (const file of ["credits.txt", ...sheets]) {
    assert(
      readFileSync("public/" + file).equals(readFileSync("dist/" + file)),
      file,
    );
  }
}
