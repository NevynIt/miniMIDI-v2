"""Read only selected header ranges. Keep paths and metadata local to the ignored build."""

from rig import *
import base64


def select(port, cid, choices, output="meta.json"):
    previous, files = json.loads((BUILD / "inventory.json").read_text())
    check(cid == previous, "Media changed")
    names = list(files)
    selected = []
    for i in choices:
        name = names[i]
        selected.append(name)
        if name.lower().endswith(".dspreset"):
            selected.extend(
                p
                for p in names
                if p.startswith(name.rsplit("/", 1)[0] + "/") and p.lower().endswith(".wav")
            )
    records = {}
    for path in dict.fromkeys(selected):
        size = files[path]
        pieces = []

        def get(pos, n):
            check(pos >= 0 and 0 < n <= 2**20 and pos + n <= size, "Invalid header range")
            out = b""
            while len(out) < n:
                n2 = min(2048, n - len(out))
                check(request(port, f"get {pos + len(out)} {n2} {path}") == f"data {n2}", "header")
                chunk = port.read(n2)
                check(len(chunk) == n2, "data length")
                out += chunk
            pieces.append([pos, base64.b64encode(out).decode()])
            return out

        if path.lower().endswith(".dspreset"):
            get(0, size)
        else:
            h = get(0, 12)
            check(h[:4] == b"RIFF", "Unsupported container")
            pos = 12
            while pos + 8 <= size:
                a = get(pos, 8)
                n = int.from_bytes(a[4:], "little")
                if a[:4] == b"LIST" and n >= 4 and h[8:] == b"sfbk":
                    if get(pos + 8, 4) == b"pdta":
                        get(pos + 12, n - 4)
                    else:
                        sub = pos + 12
                        while sub + 8 <= pos + 8 + n:
                            chunk = get(sub, 8)
                            length = int.from_bytes(chunk[4:], "little")
                            sub += 8 + length + (length & 1)
                if a[:4] in (b"fmt ", b"smpl"):
                    get(pos + 8, n)
                pos += 8 + n + (n & 1)
        (BUILD / "ranges.json").write_text(
            json.dumps({path: dict(pieces=pieces, size=size, crc=0)})
        )
        print("Read bounded metadata", size, flush=True)
        port.timeout = 390
        _, length, crc = request(port, "crc " + path).split()
        check(int(length) == size, "Changed media")
        records[path] = dict(pieces=pieces, size=size, crc=int(crc))
        print("verified source", len(records), size, flush=True)
    (BUILD / output).write_text(json.dumps(records))
    (BUILD / output).chmod(0o600)
    print(request(port, "stats"))


if __name__ == "__main__":
    with run() as port:
        select(port, mount(port), map(int, sys.argv[1:]))
