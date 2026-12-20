"""Drive the native and WebAssembly engines in lockstep. Only memory sinks."""
import csv
import json
from pathlib import Path
import struct
import subprocess
import zlib

stop = Path("/tmp/minimidi-watch-20261219/STOP")
build = Path("build/r08")
source = "be022f0b0d8e:labs/lua-runtime/r07/"
names = ("First Light", "Glass Tide", "Night Train", "Night Ferry", "Tide", "Afterglow")


def fixture(name):
    return subprocess.check_output(["git", "show", source + name])


def ask(line):
    if stop.exists() or stop.is_symlink():
        raise SystemExit("STOP")
    answers = []
    for proc in engines:
        proc.stdin.write(line + "\n")
        proc.stdin.flush()
        text = proc.stdout.readline().strip()
        assert text, (line, proc.poll())
        answers.append(json.loads(text) if text[0] in "[{" else text)
    a, b = answers
    if line == "status":
        # Native pointers are 64 bits, WASM pointers 32. Compare accounting
        # separately and require all completed setups to leave zero live bytes.
        a["heap"] = b["heap"] = [s["automation"].pop() for s in answers]
        if a["script"] and b["script"]:
            assert a["duet"][4] and b["duet"][4]
            a["duet"][4] = b["duet"][4] = -1
    assert a == b, (line, a, b)
    return a


def ok(line):
    assert ask(line) == "OK", line


def state():
    s = ask("status")
    assert s["seq"][12:14] == [0, 0] and not s["drops"] and not s["engine"][3], s
    assert not s["script"] and s["duet"][4] == 0, s
    return s


def render(blocks):
    digest, left, right = ask("run " + str(blocks))
    assert min(left, right) > 0, (blocks, left, right)
    return f"{digest:08x}"


def install(text, accepted):
    payload = text.encode("ascii")
    ok(f"upload 5 {len(payload)}")
    for pos in range(0, len(payload), 192):
        ok(f"chunk {pos} {payload[pos:pos+192].hex()}")
    assert ask("install") == ("OK" if accepted else "ERR")


def save():
    length = ask("snapshot")["length"]
    data = b"".join(bytes.fromhex(ask("fetch " + str(i))["data"]) for i in range(0, length, 384))
    ok("cancel")
    assert len(data) == length and data[:4] == b"MMS1" and data[456:].find(b"SQP1") >= 0
    assert zlib.crc32(data[8:]) == struct.unpack_from("<I", data, 4)[0]
    return data


def reopen(data):
    ok("project " + str(len(data)))
    for i in range(0, len(data), 320):
        ok(f"part {i} {data[i:i+320].hex()}")
    ok("recall")


def compare_r07():
    for name in ("afterglow.sqc", "installed.json"):
        assert (Path("studio/setup") / name).read_bytes() == fixture(name)
    assert Path("studio/afterglow.lua").read_bytes().endswith(fixture("afterglow.lua"))
    ok("show 5")
    ok("trace")
    ok("detach")
    checksum = render(26422)  # 1,691,008 PCM frames, 1,690,992 sequencer frames
    s = state()
    assert s["automation"][:2] == [1, 368] and s["routes"][9] == 64
    ok("!eval " + fixture("edit.lua").decode().strip())
    render(735)
    ok("endtrace")
    assert state()["routes"][9] == 2
    expected, notes, actual, delivered = [], [], [], []
    for row in csv.DictReader(fixture("expected.csv").decode().splitlines()):
        if row["run"] != "afterglow":
            continue
        f, tr, a, b, status = (int(row[k]) for k in ("frame", "track", "a", "b", "status"))
        expected.append((f, row["kind"], tr, a, b, status))
        if row["kind"] == "minor":
            minor = a >= 64
        if tr == 7:
            for d in ([0] if int(row["side"]) else [0, 3 if minor else 4, 7]):
                notes.append((f, a+d, b, status))
    for line in (build / "trace.csv").read_text().splitlines():
        f, k, tr, a, b, status = map(int, line.split(","))
        if k == -2:
            delivered.append((f, a, b, status))
        elif k == -1:
            kind = "orbit" if tr != 7 else ("on" if b else "off")
            actual.append((f, kind, tr, a, b, status))
        else:
            assert k == 4 and 3 <= tr <= 6
            if tr == 5:
                actual.append((f, "filter74", -1, 11+9*a, 0, 0))
                actual.append((f, "delay", -1, 26+5*a, 0, 0))
            else:
                actual.append((f, {3:"scene", 4:"minor", 6:"cc74"}[tr], -1, a, 0, 0))
    for a, b in ((actual, expected), (delivered, notes)):
        for i, (x, y) in enumerate(zip(a, b)):
            assert x == y, (i, x, y)
        assert len(a) == len(b), (len(a), len(b))
    print("R07 ordered events", len(actual), "real rack B messages", len(delivered), "two passes", checksum)


def exercise(i):
    ok(f"show {i}")
    ok("clear")
    ok("detach")
    # Two full laps and at least one further downbeat without controller traffic.
    bpm = (112, 117.188, 112, 120, 98, 109)[i]
    blocks = int((16 if i == 2 else 8) * 8 * 60 * 750 / bpm) + 375
    checksum = render(blocks)
    s = state()
    count = s["automation"][1]
    assert s["show"][0] == i and s["show"][4] and s["automation"][0] and count > 10, s
    assert s["rack"][1:] == ([6,0] if i == 1 else [2,3])
    if i == 5:
        assert all(s["images"])
    ok("lead")
    render(3456)
    assert state()["automation"][:2] == [0,count]
    ok("follow")
    render(3456)
    assert state()["automation"][1] > count
    # Change an actual grid row in the current slot and a mixer fader.
    tr = (1,1,1,1,5,8)[i]
    grid = ask(f"score grid {tr} 7")
    lane = grid["lanes"][tr-1]
    at = min(112 if i in (1,3,4,5) else 8, lane[3])
    pos = f"{tr} {lane[0]} {at}"
    was = ask("score step " + pos)["hit"][0]
    ok("score flip " + pos)
    hit = ask("score step " + pos)["hit"]
    assert bool(was) != bool(hit[0])
    ok(f"master {70+i}")
    ok(f"tempo {119+i}")
    before = state()
    data = save()
    assert data[16] == 3 and b"mm.project" in data
    assert not state()["show"][4]
    ok(f"show {(i+1)%6}")
    render(127)
    reopen(data)
    after = state()
    for key in ("master","rack","images","strips","routes","audio","buses"):
        assert before[key] == after[key], (key,before[key],after[key])
    assert after["seq"][2] == 119+i and after["seq"][5] == before["seq"][5]
    assert after["automation"][0] and after["show"][4] and after["show"][0] == i
    if ask(f"score grid {tr} 0")["lanes"][tr-1][0] != lane[0]:
        ok("halt")
        ok(f"score launch {tr} {lane[0]}")
    assert ask("score step "+pos)["hit"] == hit
    if not state()["show"][4]:
        ok("follow")
        ok("start")
    ok("detach")
    render(4800)
    assert state()["automation"][1] > 0 and state()["seq"][3] >= 49
    ok("halt")
    ok("lead")
    manual = save()
    assert manual[16] == 0
    reopen(manual)
    assert state()["show"][1] == state()["show"][4] == 0
    ok("start")
    render(1000)
    assert state()["automation"][1] == 0
    print(f"{names[i]:12} {blocks*64:7} frames {count:3} cues {checksum} {s['seq'][5]:3} rows "
          f"{len(data):4} B saved  Lua {s['heap']} B  edit {pos}")


def setup_tests():
    ok("show 4")
    source = Path("studio/parts/show.lua").read_text()
    before = state()
    for bad in [fixture("error.lua").decode(), "mm.project.start()", source.replace("p.start()", ""),
                source + "p.tempo(121)", source.replace("p.start()", "while true do end"),
                source.replace("p.start()", "local a={} for i=1,9999 do a[i]=i end p.start()"),
                source.replace('"Band"', '"Orbit"'), source.replace("p.start()", "os.exit()")]:
        install(bad, False)
        assert state() == before
    install(source.replace("50, 46", "54, 46").replace("p.start()", "p.tempo(133) p.start()"), True)
    assert state()["seq"][2] == 133
    assert ask("score step 5 0 1")["hit"][1] == 66
    print("8 rejected setups kept playback intact. Custom Tide at 133 BPM starts on 66.")


def action_tests():
    ok("show 0")
    render(64)
    s = state()
    assert s["echoFeedback"] == 69 and s["strips"][2] >> 8 == 38
    assert (s["knobs"][0] >> 8) & 127 == 20
    ok("lead")
    ok("cc 1 12 41")
    render(300)
    assert state()["echoFeedback"] == 41
    ok("follow")
    render(300)
    assert state()["echoFeedback"] != 41
    ok("show 3")
    for i, (mode, routes) in enumerate([(1, [1,2]), (5, [2,1]), (1, [1,2]), (2, [3,1])]):
        if i:
            render(2999)
            assert state()["automation"][1] == i*2
        ask("run 1")
        s = state()
        assert s["automation"][1:5] == [2*i+2, 13, i, 192000*i], s
        assert s["buses"][0] == mode and s["routes"][2:4] == routes
    ok("show 4")
    ok("key 1 77 85")
    render(80)
    events = state()["engine"][2]
    ok("upload 5 64")
    ok("detach")
    assert ask("chunk 0 00") == "ERR"
    render(8)
    assert state()["engine"][2] == events + 1
    render(2000)
    assert state()["show"][4] and state()["automation"][1] > 4
    # In-memory boot banks only. Recall must retain this edit without re-running Lua.
    ok("master 67")
    ok("boot save")
    count = state()["automation"][5]
    ok("boot load")
    render(100)
    s = state()
    assert s["master"] == 67 and s["automation"][5] == count and s["automation"][0] == 1
    print("Sweep takeover, four paired route/FX boundaries, editor detach and virtual boot passed.")


def legacy():
    old = subprocess.check_output(["git","show","af7300e19038:labs/usb-descriptors/studio/AFTER.MMS"])
    data = bytearray.fromhex(json.loads(old)["bytes"])
    assert data[16] == 5
    for flags in (5, 7):
        data[16] = flags
        struct.pack_into("<I", data, 4, zlib.crc32(data[8:]))
        reopen(data)
        render(2048)
        s = ask("status")
        assert s["script"] and s["show"][4] and s["automation"][:2] == [0,0]
        ok("quiet")
    print("Original MMS1 Afterglow and its old two-flag variant each ran one legacy job.")


if __name__ == "__main__":
    engines = [subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
               for cmd in (["build/r08/pico"], ["node", "r08/wasm.cjs"])]
    try:
        compare_r07()
        for i in range(6):
            exercise(i)
        setup_tests()
        action_tests()
        legacy()
    finally:
        for engine in engines:
            engine.stdin.close()
            engine.wait()
