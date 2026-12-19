"""Exercise board A as a MIDI-to-USB sampler. Anonymous digital capture only."""

import re
import array
import math
import zlib
from perform import *


def endpoints():
    # Physical A only, bound by both port and serial.
    usb = Path("/sys/bus/usb/devices/5-1")
    for _ in range(60):
        time.sleep(0.1)
        if not (usb / "serial").exists():
            continue
        identity = [(usb / k).read_text().strip() for k in ("idVendor", "idProduct", "serial")]
        check(identity == ["cafe", "40bc", UID], "Unexpected USB target")
        for path in Path("/sys/class/sound").glob("pcmC*D0c"):
            if usb.resolve() not in path.resolve().parents:
                continue
            card = re.fullmatch(r"pcmC(\d+)D0c", path.name)[1]
            midi = path.with_name("midiC" + card + "D0")
            if usb.resolve() in midi.resolve().parents and all(
                (Path("/dev/snd") / p.name).is_char_device() for p in (path, midi)
            ):
                return "hw:" + card + ",0", Path("/dev/snd") / midi.name
    raise RuntimeError("Missing A sampler endpoints")


def capture(port):
    device, midi = endpoints()
    # Receive no system audio. Only the sample player's own PCM endpoint.
    with tempfile.TemporaryFile() as frames, open(midi, "wb", buffering=0) as out:
        rec = subprocess.Popen(
            [
                "arecord",
                "-q",
                "-D",
                device,
                "-t",
                "raw",
                "-f",
                "S16_LE",
                "-r",
                "48000",
                "-c",
                "2",
                "-d",
                "5",
            ],
            stdout=frames,
            stderr=subprocess.PIPE,
        )
        try:

            def play_at(at, *message):
                time.sleep(max(0, start + at - time.monotonic()))
                check(rec.poll() is None and not STOP.exists(), "Capture stopped")
                out.write(bytes(message))

            start = time.monotonic()
            play_at(0.40, 0x90, 60, 100)
            play_at(1.40, 0x80, 60, 0)
            play_at(1.80, 0xB0, 120, 0, 0xC0, 1)
            play_at(1.93, 0x90, 75, 100)
            play_at(2.84, 0x80, 75, 0)
            play_at(3.20, 0xB0, 120, 0, 0xC0, 0, 0xB0, 91, 127)
            play_at(3.30, 0x90, 60, 100)
            play_at(4.30, 0x80, 60, 0)
            _, err = rec.communicate(timeout=3)
            check(rec.returncode == 0 and not err, "ALSA capture " + err[:80].decode())
        finally:
            if rec.poll() is None:
                rec.terminate()
                rec.wait(timeout=2)
        frames.seek(0)
        data = array.array("h", frames.read())
        check(len(data) == 48000 * 2 * 5, "Bad frame count")
        for at in (0.40, 1.93, 3.30):
            lo = int((at + 0.1) * 96000)
            segment = data[lo : lo + 48000]
            rms = round(math.sqrt(sum(x * x for x in segment) / len(segment)), 2)
            print("note", at, "rms", rms, "peak", max(map(abs, segment)))
            check(rms > 2, "Quiet passage")
        # Match the exact 640-block dry PCM from the timing build.
        first = next(i // 2 for i, x in enumerate(data) if x)
        matches = []
        for offset in range(64):
            base = (first - offset) * 2
            crc = 0
            for i in range(base, base + 640 * 128, 128):
                crc = zlib.crc32(data[i : i + 128 : 2], crc)
                crc = zlib.crc32(data[i + 1 : i + 128 : 2], crc)
            if crc == expected:
                matches.append(offset)
        print("matched dry frames", 40960 if matches else 0, "onset offset", matches)
        return bool(matches)


def improvise(port, overlap, seed=None):
    import random

    # Draw each note on the host *after* priming, at the instant we send it.
    # The seed never reaches the player.
    if seed is None:
        seed = int(os.environ.get("R12_SEED", int.from_bytes(os.urandom(4), "little")))
    rng = random.Random(seed)
    device, midi = endpoints()
    prior = fields(request(port, "stats"))
    events = []
    with tempfile.TemporaryFile() as frames, open(midi, "wb", buffering=0) as out:
        rec = subprocess.Popen(
            [
                "arecord",
                "-q",
                "-D",
                device,
                "-t",
                "raw",
                "-f",
                "S16_LE",
                "-r",
                "48000",
                "-c",
                "2",
                "-d",
                "10",
            ],
            stdout=frames,
            stderr=subprocess.PIPE,
        )
        try:
            time.sleep(0.35)
            out.write(bytes([0xB0, 120, 0]))
            for i in range(32):
                check(rec.poll() is None and not STOP.exists(), "Capture stopped")
                # Choose a register on the piano or one of four 24-bit takes per zone.
                program = rng.randrange(2)
                key = rng.randint(48, 98) if program else rng.randint(34, 90)
                velocity = rng.randint(30, 127)
                events.append((program, key, velocity))
                if not overlap:
                    out.write(bytes([0xB0, 120, 0]))
                out.write(
                    bytes([0xC0, program, 0xB0, 91, 127 if i % 2 else 0, 0x90, key, velocity])
                )
                time.sleep(0.17)
                out.write(bytes([0x80, key, 0]))
                time.sleep(0.10)
            out.write(bytes([0xB0, 120, 0]))
            _, err = rec.communicate(timeout=3)
            check(rec.returncode == 0 and not err, "Capture error " + err[:80].decode())
        finally:
            if rec.poll() is None:
                rec.terminate()
                rec.wait(timeout=2)
        frames.seek(0)
        data = array.array("h", frames.read())
        check(len(data) == 960000 and max(map(abs, data)) > 200, "Bad capture")
    result = fields(request(port, "stats"))
    delta = {
        k: int(result[k]) - int(prior[k])
        for k in (
            "keys",
            "cold",
            "attacks",
            "steals",
            "dropped",
            "clips",
            "missing",
            "gaps",
            "bad",
            "errors",
            "sectors",
            "blocks",
        )
    }
    print(
        "budget",
        result["kb"],
        "meanUs",
        result["meanUs"],
        "maxUs",
        result["maxUs"],
        "pageUs",
        result["pageUs"],
    )
    print(
        "improvise",
        seed,
        "overlap",
        overlap,
        "piano",
        sum(p == 0 for p, k, v in events),
        "distinct",
        len(set((p, k) for p, k, v in events)),
        delta,
        flush=True,
    )
    check(delta["keys"] == 32 and not delta["bad"] and not delta["errors"], "USB or SD error")
    return delta


if __name__ == "__main__":
    with run(usb=True) as port:
        cid = mount(port)
        print(request(port, "speed"))
        if "--fast-verify" in sys.argv:
            check(request(port, "burst 1") == "ok", "SD mode")
        stage(
            port,
            BUILD / next((a for a in sys.argv[1:] if not a.startswith("--")), "bank2.mmi"),
            cid,
        )
        demo = "--play" in sys.argv
        if not demo:
            expected = int(play(port, 0, 60, 1, 640, 3, 40)["pcm"], 16)
        print(request(port, "live"))
        try:
            if demo:
                print(
                    "Sampler ready. Monitor 48 kHz USB audio and send MIDI. Ctrl-C ends.",
                    flush=True,
                )
                while not STOP.exists():
                    time.sleep(2)
                    print(request(port, "stats"), flush=True)
            else:
                matched = capture(port)
        finally:
            stats = request(port, "stats")
            print(stats)
        if not demo:
            info = fields(stats)
            check(
                int(info["attacks"]) == 5 and all(int(info[k]) == 0 for k in ("bad", "errors")),
                "USB performance mismatch",
            )
            if "--compare" in sys.argv:
                for rate in (0, 1000, 800, 600):
                    check(request(port, "budget " + str(rate)) == "ok", "Configuration")
                    improvise(port, True, 1560745901)
                check(request(port, "budget 800") == "ok", "Configuration")
            if "--improvise" in sys.argv:
                a = improvise(port, False)
                b = improvise(port, True)
                print(request(port, "stats"))
                check(not a["cold"] and not b["cold"], "An attack was absent")
            if "--replay" in sys.argv:
                # The host, never the sampler, knows these earlier improvisations.
                for seed in (397972535, 2603627643, 629952167, 887543777, 1560745901):
                    check(request(port, "budget 800") == "ok", "Configuration")
                    delta = improvise(port, True, seed)
                    check(not delta["cold"] and not delta["dropped"], "Late or dropped attack")
                print(request(port, "stats"))
            if "--stress" in sys.argv:
                for seed in (1560745901, None, None, None):
                    check(request(port, "budget 800") == "ok", "Configuration")
                    delta = improvise(port, True, seed)
                    check(not delta["cold"] and not delta["dropped"], "Late or dropped attack")
                print(request(port, "stats"))
            check(
                matched and not int(info["clips"]) and not int(info["missing"]),
                "Five-second capture was imperfect",
            )
