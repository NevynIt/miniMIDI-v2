// MIT · Run in labs/mmedia. Package only named, redistributable assets.
// No reads from an attached medium, directory scanning or sibling builds.
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { resolve, join } from "node:path";
import { build } from "vite";
import { zipSync } from "fflate";
import { crc32 } from "node:zlib";

const edition = "N8-C5 · 115.01";
const folder = "miniMIDI/R115-01";
const [staged, output] = process.argv.slice(2);
if (!output) throw Error("node r115/pack.mjs <engines> <new directory>");
const digest = (bytes) => createHash("sha256").update(bytes).digest("hex");
const utf8 = (name) => readFileSync(name, "utf8");
const once = (text, pattern, replacement) => {
  let count = 0;
  const result = text.replace(pattern, () => {
    ++count;
    return replacement;
  });
  assert.equal(count, 1, String(pattern));
  return result;
};
const outputPath = resolve(output);
mkdirSync(outputPath);
const dir = join(outputPath, folder);
mkdirSync(dir, { recursive: true });
const files = {};
function add(name, data) {
  assert.match(name, /^[A-Z0-9]+\.[A-Z0-9]+$/);
  const bytes = Buffer.from(data);
  writeFileSync(join(dir, name), bytes, { flag: "wx" });
  files[name] = bytes;
}

// IIFE library builds inline Vite assets, including the SpessaSynth audio
// worklet. The virtual Reed exporter is compiled by the normal Vite plugin.
async function bundle(entry) {
  const result = await build({
    mode: "card",
    publicDir: false,
    logLevel: "error",
    build: {
      write: false,
      target: "es2022",
      minify: "esbuild",
      lib: { entry, name: "NightKeys", formats: ["iife"] },
      rollupOptions: { output: { inlineDynamicImports: true } },
    },
  });
  const chunks = (Array.isArray(result) ? result[0] : result).output;
  assert.equal(chunks.length, 2);
  const js = chunks.find((x) => x.type === "chunk");
  assert.deepEqual(js.imports, []);
  assert.deepEqual(js.dynamicImports, []);
  const css = chunks.find((x) => x.fileName.endsWith(".css"));
  return { js: js.code.replace(/<\/script/gi, "<\\/script"), css: css.source };
}
function menu(page) {
  return once(
    page,
    'href="/minimidi" aria-label="miniMIDI Labs"',
    'href="./START.HTM" aria-label="miniMIDI card menu"',
  )
    .replace(
      '<html lang="en">',
      '<html lang="en" data-edition="' + edition + '">',
    )
    .replaceAll('href="./credits.txt"', 'href="CREDITS.TXT"')
    .replaceAll('href="credits.txt"', 'href="CREDITS.TXT"');
}
const original = menu(utf8("index.html"));
function assemble(html, code, sheets = "") {
  const withStyles = once(
    html,
    '<link rel="stylesheet" href="./src/style.css" />',
    "<style>" + code.css + sheets + "</style>",
  );
  const page = once(
    withStyles,
    '<script type="module" src="./src/main.ts"></script>',
    "<script>" + code.js + "</script>",
  );
  assert(!page.includes('src="./src/'));
  assert(!html.includes('href="/minimidi"'));
  return page;
}
const launcher = once(
  original,
  /<a id="reedBack"[\s\S]*?(?=<button id="sound")/,
  '<div class="tools"><a href="MMEDIA.HTM">mMedia</a><a href="APC.HTM#pads">APC Live</a></div>',
)
  .replace("<h1>mMedia</h1>", "<h1>Card studio</h1>")
  .replace(/<title>.+?<\/title>/, "<title>Night Keys · miniMIDI</title>")
  .replace(
    /<div class="intro">[\s\S]*?(?=<footer>)/,
    '<section id="r115" aria-labelledby="cardTitle"></section>',
  )
  .replace(
    /<footer>[\s\S]*?<\/footer>/,
    '<footer><a href="MMEDIA.HTM">Sample library</a><a href="LOCAL.TXT">Local opening guide</a><a href="CREDITS.TXT">Credits</a><a href="LICENSE.TXT">License</a></footer>',
  );
add("START.HTM", assemble(launcher, await bundle("r115/start.js")));

// Use a direct rule per sheet. Browser CSS custom properties have size limits.
const artwork = [0, 1, 2]
  .map(
    (n) =>
      '.tile[data-sheet="' +
      n +
      '"]{background-image:url("data:image/png;base64,' +
      readFileSync("public/soundfonts-" + n + ".png").toString("base64") +
      '")}',
  )
  .join("");
const full = once(
  original,
  "<h1>mMedia</h1>",
  '<h1>mMedia</h1><small class="cardEdition">' + edition + "</small>",
);
add("MMEDIA.HTM", assemble(full, await bundle("r115/editor.js"), artwork));

assert(
  readFileSync(join(staged, "alpha.js")).equals(readFileSync("r115/alpha.js")),
  "Rebuild r115/alpha.js first",
);
const live = utf8(join(staged, "live.html"));
function livePage(page) {
  const packed = once(
    menu(page),
    'home.href = "https://nevynit.github.io/miniMIDI-v2/";',
    'home.href = "./START.HTM";',
  );
  assert(!/<script[^>]+ src=|<link rel="stylesheet"/.test(packed));
  return once(
    packed,
    "</h1>",
    '</h1><small class="cardEdition">' + edition + "</small>",
  );
}
add("APC.HTM", livePage(live));

// R101 has its own 48-frame sampled engine and 16-second rehearsal.
// Keep its original four scripts in order after the controls are present.
const web = join(staged, "source/labs/apc-emulator/web");
const alpha = (name) => utf8(join(web, "r101", name));
const rehearsal = alpha("index.html")
  .replace('<a href="../live/">', '<a href="APC.HTM">')
  .replace(
    "<h1>APC Live <span>· Eight bars on Alpha</span></h1>",
    "<h1>Alpha simulation <span>· Eight bars</span></h1>",
  )
  .replace(
    "Hardware untested · Hub, SD and local speaker disabled in the handoff",
    "Local simulation · No physical board connection",
  );
const scripts = [];
let show = rehearsal
  .replace(
    /<link rel="stylesheet" href="([^"]+)">/g,
    (_, file) => "<style>" + alpha(file) + "</style>",
  )
  .replace(/<script defer src="([^"]+)"><\/script>/g, (_, file) => {
    scripts.push(
      "<script>\n" +
        alpha(file.split("?")[0]).replace(/<\/script/gi, "<\\/script") +
        "\n</script>",
    );
    return "";
  });
assert.equal(scripts.length, 4);
add(
  "ALPHA.HTM",
  livePage(once(show, "</body>", scripts.join("\n") + "</body>")),
);
const bank = readFileSync("r98/stage/BANK.BIN");
assert.equal(crc32(bank), 0xbf5ab681);
add("BANK.BIN", bank);
add("LOCAL.TXT", readFileSync("r115/LOCAL.txt"));
add("LICENSE.TXT", readFileSync("LICENSE"));
add(
  "CREDITS.TXT",
  utf8("public/credits.txt") +
    "\n\nAPC Live · GridPico and miniMIDI · NevynIt\n" +
    utf8("LICENSE") +
    "\n\nEmscripten\n" +
    utf8("/opt/emsdk/upstream/emscripten/LICENSE"),
);

const manifest = {
  format: "miniMIDI-card-1",
  edition,
  folder,
  launcher: "START.HTM",
  mmedia: "MMEDIA.HTM",
  simulator: "APC.HTM",
  alphaRehearsal: "ALPHA.HTM",
  dependencies: {
    live: "3e51dc1857a76ee8c4a7ca0192a71ab9c0dfe433",
    drives: "507a3d9baeccff490bf7af756dfd1278d3427f6d",
    bank: "afd6c86643137193e262bf1ee7957ff1668a95de",
    originalLiveSha256: digest(live),
    alphaWasmSha256: digest(readFileSync(join(staged, "alpha.wasm"))),
    packageLockSha256: digest(readFileSync("package-lock.json")),
  },
  take: {
    notes: [[62, 65, 69], [69], [65], [72]],
    rate: 48000,
    frames: 96000,
    gateMs: 64,
    stepMs: 500,
    attack: 5,
    release: 38,
    browserPcm16: ["df012e12"],
    alphaModelPcm16: ["8626e3cc", "58859586"],
  },
  files: Object.entries(files).map(([name, b]) => ({
    name,
    bytes: b.length,
    sha256: digest(b),
  })),
};
add("PACK.JSON", JSON.stringify(manifest, null, 2) + "\n");
add(
  "SHA256.TXT",
  Object.entries(files)
    .map(([path, b]) => digest(b) + "  " + path + "\n")
    .join(""),
);
const archive = zipSync(
  Object.fromEntries(
    Object.entries(files).map(([path, b]) => [folder + "/" + path, b]),
  ),
  { mtime: new Date(2026, 11, 21), level: 6 },
);
writeFileSync(join(outputPath, "R115.zip"), archive, { flag: "wx" });
console.log(
  folder,
  Object.fromEntries(Object.entries(files).map(([k, b]) => [k, b.length])),
);
console.log("R115.zip", archive.length, digest(archive));
