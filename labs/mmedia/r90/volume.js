import { boot, fs } from "./fatfs.js";
const decode = (b64) => Uint8Array.from(atob(b64), (c) => c.charCodeAt(0));
export async function volume(files) {
  const api = (await WebAssembly.instantiate(decode(fs))).instance.exports;
  api._initialize();
  const ram = new Uint8Array(api.memory.buffer);
  // R65 blank volume stores two identical empty FATs at sectors 1 and 33.
  // Only the boot sector and first four bytes of each FAT are nonzero.
  ram.set(decode(boot), api.image());
  ram.copyWithin(api.image() + 33 * 512, api.image() + 512, api.image() + 516);
  let root = "REED";
  function ok(code) {
    if (code !== 0) throw Error("FAT16 operation failed (" + code + ")");
  }
  function path(name, i = 0) {
    const bytes = new TextEncoder().encode(name + "\0");
    if (bytes.length > 128 || name.includes("\0")) throw Error("Bad name");
    ram.set(bytes, api.name(i));
  }
  const card = {
    get root() {
      return root;
    },
    get reads() {
      return api.count(0);
    },
    get writes() {
      return api.count(1);
    },
    mount() {
      ok(api.remount());
    },
    move(next) {
      if (!/^[A-Z0-9 ]{1,32}$/.test(next)) throw Error("Invalid folder name");
      path(root);
      path(next, 1);
      ok(api.move());
      root = next;
    },
    read(name) {
      path(root + "/" + name);
      const n = api.transfer(-1);
      if (n === -1) return null;
      if (n < 0) throw Error("Cannot read " + name);
      return ram.slice(api.data(), api.data() + n);
    },
    write(name, bytes) {
      path(root + "/" + name);
      if (bytes.length > 65536) throw Error("Asset too large");
      ram.set(bytes, api.data());
      if (api.transfer(bytes.length) !== bytes.length)
        throw Error("Cannot write " + name);
    },
    remove(name) {
      path(root + "/" + name);
      ok(api.removeFile());
    },
  };
  card.mount();
  path(root);
  ok(api.folder());
  path(root + "/Keys");
  ok(api.folder());
  for (const [name, data] of files) card.write(name, data);
  card.mount();
  return card;
}
