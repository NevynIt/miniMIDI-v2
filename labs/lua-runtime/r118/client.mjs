// One complete request line in, one complete reply line out. No arbitrary commands.
const codes = [
  "ok",
  "waiting",
  "ready",
  "applied",
  "missing",
  "late",
  "stale",
  "reboot",
  "invalid",
  "feedback",
  "cpu",
  "ram",
  "lanes",
  "busy",
  "refused",
  "conflict",
  "unavailable",
  "panic",
];
const fields = ["tone", "volume", "pan", "x", "y"];
export const instruments = ["Kit", "Bass", "Reed", "Pad", "Lead", "Bell", "Pluck", "Organ"];
function int(x, max = 0xffffffff) {
  if (!Number.isInteger(x) || x < 0 || x > max) throw Error("out of range");
  return x;
}
function le(x) {
  return [int(x) & 255, (x >>> 8) & 255, (x >>> 16) & 255, x >>> 24];
}
function pair(x) {
  return [int(x, 65535) & 255, x >>> 8];
}
function word(a, i) {
  return a[i] | (a[i + 1] << 8);
}
function u32(a, i) {
  return (word(a, i) + word(a, i + 2) * 65536) >>> 0;
}
export function crc(bytes) {
  let c = 65535;
  for (const byte of bytes) {
    c ^= byte << 8;
    for (let i = 0; i < 8; i++) c = ((c << 1) ^ (c & 32768 ? 0x1021 : 0)) & 65535;
  }
  return c;
}
export function line(op, tag, payload) {
  if (!/^[HIRGQTPCDF]$/.test(op) || payload.length > 30) throw Error("musical command only");
  const b = [...pair(tag), ...payload];
  b.push(...pair(crc([op.charCodeAt(0), ...b])));
  return (
    "M1" +
    op +
    b
      .map((x) => int(x, 255).toString(16).padStart(2, "0"))
      .join("")
      .toUpperCase() +
    "\n"
  );
}
export function parse(text, op, tag) {
  if (
    typeof text !== "string" ||
    text.length > 155 ||
    !/^M1[A-Z](?:[A-F0-9]{2}){5,73}\n?$/.test(text) ||
    text[2] !== op
  )
    throw Error("invalid response");
  const b = Uint8Array.from(text.slice(3).match(/../g), (v) => parseInt(v, 16));
  if (word(b, 0) !== tag || crc([op.charCodeAt(0), ...b.slice(0, -2)]) !== word(b, b.length - 2))
    throw Error("stale or damaged reply");
  if (!codes[b[2]]) throw Error("unknown result");
  return { status: codes[b[2]], body: b.slice(3, -2) };
}
export class MusicClient {
  constructor(exchange) {
    this.exchange = exchange;
    this.tag = 0;
    this.link = 0;
    this.id = 0;
    this.busy = false;
  }
  async request(op, args = [], size = 0) {
    if (this.busy) throw Error("request in progress");
    if (op !== "H" && !this.link) throw Error("discover first");
    const tag = (this.tag = (this.tag + 1) & 65535);
    const tx = line(op, tag, op === "H" ? [] : [...le(this.link), ...args]);
    this.busy = true;
    try {
      const ack = parse(await this.exchange(tx), op, tag);
      if (!["ok", "waiting", "ready", "applied"].includes(ack.status)) throw Error(ack.status);
      if (ack.body.length !== size) throw Error("response size");
      return size ? ack.body : ack.status;
    } finally {
      this.busy = false;
    }
  }
  async hello() {
    this.link = 0;
    const a = await this.request("H", [], 28);
    this.link = u32(a, 0);
    this.boot = u32(a, 4);
    this.id = u32(a, 16);
    return {
      session: this.link,
      boot: this.boot,
      block: u32(a, 8),
      revision: u32(a, 12),
      id: this.id,
      playing: !!a[20],
      panic: !!a[21],
      tracks: a[22],
      length: a[23],
      bpm: u32(a, 24) / 1000,
    };
  }
  async read(track, slot = 0) {
    const a = await this.request("I", [int(track, 7), int(slot, 4)], 16);
    return {
      track,
      slot,
      name: instruments[track],
      revision: u32(a, 0),
      program: a[4],
      tone: a[5],
      volume: a[6],
      pan: a[7],
      x: a[8],
      y: a[9],
      attack: a[10],
      release: a[11],
      mute: !!a[12],
      solo: !!a[13],
      liveSlot: a[14],
      stopped: !!a[15],
    };
  }
  async phrase(track, slot = 0) {
    const a = await this.request("Q", [int(track, 7), int(slot, 4)], 68);
    return { track, slot, revision: u32(a, 0), cells: a.slice(4) };
  }
  async receipt() {
    const a = await this.request("R", [], 34);
    return {
      id: u32(a, 0),
      base: u32(a, 4),
      due: u32(a, 8),
      at: u32(a, 12),
      revision: u32(a, 16),
      digest: word(a, 20),
      op: a[22] ? String.fromCharCode(a[22]) : "",
      track: a[23],
      field: a[24],
      status: codes[a[25]],
      applied: u32(a, 26),
      block: u32(a, 30),
    };
  }
  async graph() {
    const a = await this.request("G", [], 56);
    if (a[0] !== 1 || a[1] !== 3 || crc(a.slice(0, 54)) !== word(a, 54)) throw Error("graph checksum");
    return {
      boots: [2, 6, 10, 14].map((i) => u32(a, i)),
      parts: a[18],
      lr: a[19],
      room: a[25],
      revision: u32(a, 26),
      at: u32(a, 30),
      request: u32(a, 38),
      eligible: a[46],
      need: a[47],
      got: a[48],
      fault: a[49],
      status: codes[a[50]],
      token: word(a, 54),
    };
  }
  async set(track, field, value, base) {
    const id = ++this.id;
    const status = await this.request("T", [
      ...le(id),
      ...le(base),
      int(track, 7),
      int(fields.indexOf(field), 4),
      int(value, 127),
    ]);
    return { id, status };
  }
  async place(room, graph, when) {
    const id = ++this.id;
    const status = await this.request("F", [
      ...le(id),
      ...le(graph.revision),
      ...le(when),
      int(room, 2),
      ...pair(graph.token),
    ]);
    return { id, status };
  }
  async upload(track, slot, cells, base, when) {
    if (!(cells instanceof Uint8Array) || cells.length !== 64) throw Error("32 note/velocity pairs required");
    const copy = cells.slice();
    for (let i = 0; i < 64; i += 2)
      if ((copy[i] | copy[i + 1]) > 127 || (!copy[i + 1] && copy[i])) throw Error("invalid cell");
    const id = ++this.id,
      digest = crc(copy);
    this.pending = { boot: this.boot, id, track, slot, base, when, digest, cells: copy };
    await this.request("P", [
      ...le(id),
      ...le(base),
      ...le(when),
      int(track, 7),
      int(slot, 4),
      ...pair(digest),
    ]);
    for (let i = 0; i < 4; i++) await this.request("D", [...le(id), i, ...copy.slice(i * 16, i * 16 + 16)]);
    const status = await this.request("C", le(id));
    return { id, status, digest };
  }
  // Recover with reads only. A later write or reboot may make the result unknown.
  async reconcile(want = this.pending) {
    if (!want) throw Error("no pending phrase");
    const head = await this.hello(),
      receipt = await this.receipt();
    const got = await this.phrase(want.track, want.slot);
    const match =
      head.boot === want.boot &&
      receipt.op === "P" &&
      receipt.id === want.id &&
      receipt.base === want.base &&
      receipt.track === want.track &&
      receipt.field === want.slot &&
      receipt.due === want.when &&
      receipt.digest === want.digest;
    const exact = got.cells.every((v, i) => v === want.cells[i]);
    let status = match ? receipt.status : "unknown";
    if (status === "applied" && (!exact || got.revision !== receipt.revision || receipt.at !== want.when))
      status = "superseded";
    return { status, receipt, got, exact };
  }
}
