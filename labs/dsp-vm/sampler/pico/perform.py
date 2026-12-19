"""Run a verified musical workload. Keep all source names off the result log."""

from rig import *


def stage(port, path, cid=None):
    current = cid or mount(port)
    check(current == json.loads((BUILD / "inventory.json").read_text())[0], "Wrong medium")
    data = path.read_bytes()
    check(len(data) <= 16384, "Program set too large")
    check(request(port, "begin") == "ready", "Image loader")
    for pos in range(0, len(data), 64):
        block = data[pos : pos + 64]
        check(request(port, "add " + block.hex()) == f"ok {pos + len(block)}", "Bad upload")
    port.timeout = 400
    line = request(port, "verify")
    check(line.startswith("ready "), "Rejected index")
    print(line, flush=True)
    port.timeout = 15


def play(port, bank, key, voices, blocks, flags, capacity=56):
    cmd = f"play {bank} {key} {voices} {blocks} {flags} {capacity}"
    reply = request(port, cmd)
    check(reply.startswith("ok "), "No render")
    print(cmd, reply, flush=True)
    return dict(p.split("=") for p in reply.split()[1:])


if __name__ == "__main__":
    with run() as port:
        stage(port, BUILD / "bank2.mmi")
        for bank, key in [(0, 60), (1, 75)]:
            for flags in [1, 0, 3, 7]:
                play(port, bank, key, 1, 640, flags)
        play(port, 0, 60, 1, 1125, 15)
        print(request(port, "stats"))
