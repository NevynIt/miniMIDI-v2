import { preview } from "./audio";
export type Files = Map<string, File>;
export interface Item {
  path: string;
  patches: string[];
  bank?: { samples: string[][]; presets: Record<string, number[][]> };
  cover?: string;
  warning?: string;
}
export const accepted =
  /^(?:.*\/)?library\.json$|\.(sf[23]|dspreset|wav|aiff?|png|jpe?g|webp|midi?)$/i;
export async function walk(dir: any, files: Files, prefix = "") {
  for await (const h of dir.values()) {
    if (h.name.startsWith(".") || h.name === "__MACOSX") continue;
    const path = prefix + h.name;
    if (h.kind === "directory") await walk(h, files, path + "/");
    else if (accepted.test(path)) files.set(path, await h.getFile());
  }
}
// Walk RIFF headers without reading the sample payload.
async function presets(f: File) {
  const header = async (i: number) => {
    const d = new DataView(await f.slice(i, i + 12).arrayBuffer());
    return {
      id: String.fromCharCode(...new Uint8Array(d.buffer, 0, 4)),
      n: d.getUint32(4, true),
      type: String.fromCharCode(...new Uint8Array(d.buffer, 8, 4)),
    };
  };
  const root = await header(0);
  if (root.id !== "RIFF" || root.type !== "sfbk")
    throw Error("Expected SoundFont");
  let end = f.size;
  for (let i = 12, limit = 500; i + 12 <= end && limit--;) {
    const { id, n, type } = await header(i);
    if (i + 8 + n > end) break;
    if (id === "LIST" && type === "pdta") {
      end = i + 8 + n;
      i += 12;
      continue;
    }
    if (id === "phdr" && n >= 76 && n % 38 === 0 && n < 4000000) {
      const d = new DataView(await f.slice(i + 8, i + 8 + n).arrayBuffer()),
        rows = [];
      for (let j = 0; j < n - 38; j += 38)
        rows.push(
          d.getUint16(j + 22, true) +
            "/" +
            d.getUint16(j + 20, true) +
            "  " +
            new TextDecoder("windows-1252")
              .decode(new Uint8Array(d.buffer, j, 20))
              .split("\0")[0],
        );
      return rows;
    }
    i += 8 + n + (n % 2);
  }
  throw Error("Missing preset table");
}
function relative(path: string, ref: string) {
  const parts = path.split("/");
  parts.pop();
  for (const x of ref.replaceAll("\\", "/").split("/")) {
    if (!x || x === ".") continue;
    if (x === "..") {
      if (!parts.length) return "";
      parts.pop();
    } else parts.push(x);
  }
  return parts.join("/").toLowerCase();
}
export async function scan(files: Files, url: (b: Blob) => string) {
  const items: Item[] = [],
    byKey = new Map([...files].map(([p, f]) => [p.toLowerCase(), f])),
    groups = new Map<string, string[]>();
  for (const [path, f] of files) {
    if (/\.sf[23]$/i.test(path)) {
      try {
        items.push({ path, patches: await presets(f) });
      } catch {
        items.push({ path, patches: [], warning: "Invalid SoundFont header" });
      }
    }
    if (/\.dspreset$/i.test(path)) {
      const key = path.match(/^.*?\.dsbundle(?=\/)/i)?.[0] || path;
      if (!groups.has(key)) groups.set(key, []);
      groups.get(key)!.push(path);
    }
  }
  for (const [path, paths] of groups) {
    const samples: string[][] = [],
      ids = new Map<File, number>(),
      presets: Record<string, number[][]> = Object.create(null);
    let missing = 0;
    for (const p of paths) {
      try {
        const f = files.get(p)!;
        if (f.size > 8000000) throw Error();
        const xml = await f.text();
        if (/<!DOCTYPE/i.test(xml)) throw Error();
        const doc = new DOMParser().parseFromString(xml, "application/xml");
        if (doc.querySelector("parsererror")) throw Error();
        const zones: number[][] = [];
        for (const [i, group] of [...doc.querySelectorAll("group")].entries()) {
          for (const s of group.querySelectorAll("sample")) {
            const attr = (k: string) =>
              s.getAttribute(k) ??
              group.getAttribute(k) ??
              group.parentElement?.getAttribute(k);
            const num = (k: string, v: number) => Number(attr(k) ?? v);
            const file = byKey.get(relative(p, attr("path") || ""));
            if (!file || !/\.(wav|aiff?)$/i.test(file.name)) {
              missing++;
              continue;
            }
            if (!ids.has(file)) {
              try {
                const src = url(
                  /\.wav$/i.test(file.name) ? file : await preview(file),
                );
                ids.set(file, samples.length);
                samples.push([file.name, src]);
              } catch {
                missing++;
                continue;
              }
            }
            const root = num("rootNote", 60);
            zones.push([
              ids.get(file)!,
              root,
              num("loNote", root),
              num("hiNote", root),
              num("loVel", 0),
              num("hiVel", 127),
              num("tuning", 0),
              i,
            ]);
          }
        }
        if (zones.length)
          presets[
            p.slice(p === path ? p.lastIndexOf("/") + 1 : path.length + 1, -9)
          ] = zones;
        else missing++;
      } catch {
        missing++;
      }
    }
    const prefix =
      path === paths[0] ? path.slice(0, path.lastIndexOf("/") + 1) : path + "/";
    const art = [...files.keys()].filter(
      (k) => k.startsWith(prefix) && /\.(png|jpe?g|webp)$/i.test(k),
    );
    const cover = art.find((k) => /background|cover/i.test(k)) || art[0];
    items.push({
      path,
      patches: Object.keys(presets),
      bank: { samples, presets },
      cover: cover ? url(files.get(cover)!) : undefined,
      warning: missing
        ? "Missing or unsupported samples or presets"
        : undefined,
    });
  }
  return items.sort((a, b) => a.path.localeCompare(b.path));
}
