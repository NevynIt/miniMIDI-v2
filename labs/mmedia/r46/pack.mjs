// No browser or npm dependencies. Node 22.12+ from any working directory.
import { mkdirSync, readFileSync, writeFileSync, lstatSync } from "node:fs";
import { join, dirname } from "node:path";
import { pathToFileURL } from "node:url";
import { assemble, verify } from "./project.js";
import manifest from "./manifest.json" with { type: "json" };

export async function writePack(root) {
  const payloads = {};
  for (const path of [
    manifest.setup,
    manifest.index,
    manifest.song.path,
    manifest.song.reference,
    manifest.license,
  ])
    payloads[path] = readFileSync(
      new URL(path === manifest.license ? "../LICENSE" : path, import.meta.url),
    );
  const files = assemble(payloads);
  await verify(files);
  mkdirSync(root); // Refuse to replace an existing performance.
  for (const [path, file] of files) {
    mkdirSync(dirname(join(root, path)), { recursive: true });
    writeFileSync(join(root, path), new Uint8Array(await file.arrayBuffer()), {
      flag: "wx",
    });
  }
}

export function readPack(root) {
  const files = new Map();
  for (const path of ["manifest.json", ...manifest.files.map((x) => x.path)]) {
    let source = root;
    for (const part of path.split("/")) {
      source = join(source, part);
      if (lstatSync(source).isSymbolicLink())
        throw Error("Refusing link · " + path);
    }
    const stat = lstatSync(source);
    if (
      !stat.isFile() ||
      stat.size > (manifest.files.find((f) => f.path === path)?.bytes ?? 16384)
    )
      throw Error("Unexpected file or size · " + path);
    files.set(path, new File([readFileSync(source)], path.split("/").pop()));
  }
  return files;
}

if (
  process.argv[1] &&
  import.meta.url === pathToFileURL(process.argv[1]).href
) {
  const [, , command, root] = process.argv;
  if (!root || !["build", "verify"].includes(command))
    throw Error("Use node r46/pack.mjs build|verify '/path/to/NIGHT 8'");
  if (command === "build") await writePack(root);
  const { project, pack, events } = await verify(readPack(root));
  console.log(
    project.name,
    "·",
    events.length,
    "events ·",
    pack.sources.length,
    "sources ·",
    pack.bytes.length,
    "index bytes · verified",
  );
}
