import { fingerprint, reopen } from "../src/indexer.js";
import { originals } from "./originals.js";
import reference from "./manifest.json" with { type: "json" };

export function assemble(payloads) {
  const files = new Map();
  const data = {
    ...originals(),
    ...payloads,
    "manifest.json": JSON.stringify(reference, null, 2) + "\n",
  };
  for (const [path, content] of Object.entries(data))
    files.set(path, new File([content], path.split("/").pop()));
  return files;
}

// A Save As writer may reorder JSON keys. Array order still determines programs.
function matches(value, expected) {
  if (value === expected) return true;
  if (
    !value ||
    !expected ||
    typeof value !== "object" ||
    typeof expected !== "object"
  )
    return false;
  const keys = Object.keys(expected);
  return (
    Array.isArray(value) === Array.isArray(expected) &&
    Object.keys(value).length === keys.length &&
    keys.every((k) => Object.hasOwn(value, k) && matches(value[k], expected[k]))
  );
}

// This checks the published reference, including its Save As copy. No paths or
// code supplied by the selected folder are evaluated or fetched.
export async function verify(files) {
  const header = files.get("manifest.json");
  if (!header || header.size > 16384)
    throw Error("Choose the folder containing manifest.json");
  const project = JSON.parse(await header.text());
  if (
    typeof project?.name !== "string" ||
    !/^[A-Z0-9 ]+$/.test(project.name) ||
    !project.name.trim() ||
    !matches(project, { ...reference, name: project.name })
  )
    throw Error("The project differs from the NIGHT 8 reference");
  for (const { path, bytes, crc32 } of reference.files) {
    const file = files.get(path);
    if (!file) throw Error("Missing file · " + path);
    if (
      file.size !== bytes ||
      (await fingerprint(file)) !== parseInt(crc32, 16)
    )
      throw Error("Changed file · " + path);
  }
  const bytes = new Uint8Array(await files.get(project.index).arrayBuffer());
  const pack = await reopen(bytes, files);
  const events = JSON.parse(await files.get(project.song.reference).text());
  return { project, pack, events };
}
