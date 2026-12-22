// One instance per destination. No DOM, device or clock dependencies.
function crossingEndpoint(assets) {
  const decode = (s) => Uint8Array.from(atob(s), (c) => c.charCodeAt(0));
  const encode = (bytes) => btoa(String.fromCharCode(...bytes));
  function instantiate(key) {
    const m = new WebAssembly.Instance(new WebAssembly.Module(decode(assets[key]))).exports;
    m._initialize();
    return m;
  }
  const m = instantiate("live"),
    mem = new Uint8Array(m.memory.buffer);
  const files = Object.create(null),
    tickets = {},
    roles = [101, 102, 103, 104, 105, 106];
  let upload,
    used,
    ready = false;
  function check(ok, error) {
    if (ok) return;
    const p = m.message();
    throw Error(
      error || new TextDecoder().decode(mem.subarray(p, mem.indexOf(0, p))) || "Unavailable in this state",
    );
  }
  function attach(role) {
    check(roles.includes(role) && !tickets[role], "Already attached or unknown role");
    const t = m.connectPort(role);
    check(t);
    tickets[role] = t;
  }
  function midi(role, ticket, s, a, b) {
    check(ticket && tickets[role] === ticket, "Disconnected input");
    check(m.midi(role, ticket, s, a, b));
  }
  function tap(role, n) {
    midi(role, tickets[role], 144, n, 127);
    midi(role, tickets[role], 128, n, 0);
  }
  function page(view, i) {
    check([0, 1].includes(view) && Number.isInteger(i) && i >= 0 && i <= 14 && i !== 13, "Page number");
    const role = view ? 106 : 103;
    if (m.inspect(5, view) !== 12) tap(role, 98);
    if (i === 12) return;
    if (i === 14) i = 12;
    tap(role, (4 - (i >> 3)) * 8 + (i & 7));
  }
  function open(bytes) {
    mem.set(bytes, m.staging());
    check(m.openProject(bytes.length));
    ready = true;
    m.edit(0);
    for (const role of roles) {
      delete tickets[role];
      attach(role);
    }
    page(0, 4);
    page(1, 11);
    check(m.command(0, 1));
  }
  // Audition the fixed score in isolation. Never replace the live project here.
  function replay() {
    const x = instantiate("check"),
      bytes = new Uint8Array(x.memory.buffer);
    const song = decode(assets.project);
    bytes.set(song, x.input());
    const rc = x.start(song.length, 127);
    check(!rc && x.rows() === 59, "Crossing check failed at " + rc);
    files.events = bytes.slice(x.trace(), x.trace() + x.rows() * 12);
    files.pcm = bytes.slice(x.audio(), x.audio() + 1600000);
    files.after = bytes.slice(x.output(), x.output() + x.sizeOut());
    return { events: files.events.length, pcm: files.pcm.length, after: files.after.length };
  }
  const list = (n, fn) => Array.from({ length: n }, (_, i) => fn(i));
  function snapshot() {
    const get = m.inspect;
    const panels = list(2, (i) => {
      const ptr = m.paint(i),
        msg = get(23, i);
      return {
        bank: get(22, i),
        label: new TextDecoder().decode(mem.subarray(msg, mem.indexOf(0, msg))),
        page: get(5, i),
        beat: get(6, i),
        slot: get(7, i),
        track: get(16, i),
        lights: ptr ? encode(mem.subarray(ptr, ptr + 293)) : "",
      };
    });
    const first = get(8) & 255;
    return {
      tickets: { ...tickets },
      panels,
      state: list(8, m.state),
      head: m.positionOf(2, 4),
      gen: get(0),
      streams: get(1),
      tape: get(2),
      record: get(3),
      rows: get(4),
      profile: get(8),
      keys: list((get(8) >> 8) & 255, (i) => get(9, i + first)),
      held: get(10),
      main: get(18),
      size: get(17),
      gains: list(get(12), (i) => get(11, i)),
      parent: get(13),
      cursor: get(14),
      frames: get(15),
      sounds: list(16, (i) => get(19, i)),
      limits: list(16, (i) => get(20, i)),
      routes: list(16, (i) => get(21, i)),
    };
  }
  function run([cmd, a, b, c, d, e]) {
    switch (cmd) {
      case "hello":
        return { v: 1, ready };
      case "begin":
        check(Number.isInteger(a) && a > 0 && a <= 600000, "Expected 1–600000 bytes");
        upload = new Uint8Array(a);
        used = 0;
        return {};
      case "write": {
        check(upload && a === used, "Wrong transfer offset");
        const part = decode(b);
        check(part.length <= 510 && used + part.length <= upload.length, "Wrong chunk size");
        upload.set(part, used);
        used += part.length;
        return { used };
      }
      case "open":
        check(upload && used === upload.length, "Incomplete project");
        open(upload);
        upload = null;
        return snapshot();
      case "replay":
        return replay();
      case "read": {
        const f = files[a];
        check(f && Number.isInteger(b) && b >= 0 && b < f.length, "Missing file or offset");
        return { part: encode(f.subarray(b, b + 4096)) };
      }
    }
    check(ready, "Open Crossing or an MMP project first");
    switch (cmd) {
      case "save": {
        const n = m.exportProject();
        check(n);
        files.save = mem.slice(m.staging(), m.staging() + n);
        return { save: n };
      }
      case "midi":
        midi(a, b, c, d, e);
        return {};
      case "attach":
        attach(a);
        break;
      case "detach":
        check(tickets[a] === b && m.disconnectPort(a, b), "Disconnected input");
        delete tickets[a];
        break;
      case "page":
        page(a, b);
        break;
      case "tap":
        tap(a, b);
        break;
      case "sound":
        check(m.selectSound(a, b));
        break;
      case "command":
        check(m.command(a, b));
        break;
      case "edit":
        check(m.edit(a, b, c, d, e));
        break;
      case "state":
        return snapshot();
      default:
        throw Error("Unknown X1 command");
    }
    return {};
  }
  function dispatch(args) {
    try {
      return run(args);
    } catch (e) {
      return { error: e.message };
    }
  }
  function render(frames) {
    if (!ready) return null;
    const ptr = m.renderBlock(frames);
    return ptr ? new Int16Array(mem.buffer, ptr, frames * 2) : null;
  }
  return { dispatch, render };
}
