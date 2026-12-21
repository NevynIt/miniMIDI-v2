"""Build the optional five-performance collection from completed, read-only lab builds."""

import argparse
import json
import struct
import subprocess as sp
import sys
from array import array
from hashlib import sha256
from pathlib import Path
from pages import decorate
from zipfile import ZIP_DEFLATED, ZipFile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("worktrees", type=Path)
base = parser.parse_args().worktrees


def lab(name):
    return base / name / "labs" / name


dsp, patch, seq, lua = [lab(name) for name in ("dsp-vm", "patchbay", "sequencer", "lua-runtime")]
art = Path("artifacts")
# Each team retains ownership of its firmware. Read the English guides
# and unmodified images from their own build outputs.
performances = [
    (
        "First Light",
        "Ensemble",
        art / "first-light.mp3",
        art / "miniMIDI-ensemble-{}.uf2",
        Path("ENSEMBLE.md"),
        art / "NOTICES.txt",
    ),
    (
        "Glass Tide",
        "DSP-VM",
        dsp / "build-tide/glass-tide.wav",
        dsp / "artifacts/dsp-vm-tide-{}-{}.uf2",
        dsp / "build-tide/demo/README.TXT",
        dsp / "NOTICE.md",
    ),
    (
        "Night Train",
        "Sequencer",
        seq / "fixtures/night-train.mp3",
        seq / "artifacts/sequencer-{}-{}.uf2",
        seq / "pico/PLAY.TXT",
        seq / "build/LICENSE.TXT",
    ),
    (
        "Night Ferry",
        "Patchbay",
        patch / "artifacts/night-ferry.mp3",
        patch / "artifacts/patchbay-{}-{}.uf2",
        patch / "pico/GUIDE.TXT",
        patch / "build-ferry-pico/NOTICE.TXT",
    ),
    (
        "Tide",
        "Lua",
        lua / "build-tide/Tide.wav",
        lua / "build-tide/Tide-{}.uf2",
        lua / "tide/README.md",
        lua / "build-tide/NOTICE.TXT",
    ),
]


def verify(p, chip, name):
    info = sp.check_output(["picotool", "info", p]).decode()
    assert f"family ID '{chip}'" in info, (p, info)
    data = p.read_bytes()
    assert len(data) % 512 == 0 and len(data) > 100000
    expected = 0xE48BFF56 if chip == "rp2040" else 0xE48BFF59
    flash = bytearray(2**21)
    for pos in range(0, len(data), 512):
        a, b, _flags, address, size, _num, _total, family = struct.unpack_from("<8I", data, pos)
        assert a == 0x0A324655 and b == 0x9E5D5157 and data[pos + 508 : pos + 512] == b"0o\xb1\x0a"
        if family != expected:
            continue
        dest = address - 0x10000000
        assert 0 <= dest < len(flash) and size == 256
        flash[dest : dest + size] = data[pos + 32 : pos + 32 + size]
    offset = flash.find(b"FAT12   ") - 54
    assert offset >= 0, p
    length = int.from_bytes(flash[offset + 19 : offset + 21], "little") * 512
    assert length in (768 * 512, 3840 * 512)
    disk = flash[offset : offset + length].ljust(length, b"\x00")
    # The Pico drive synthesizes the unallocated suffix as zeros. The next
    # bytes in flash are firmware data, not part of the virtual disk.
    root = 512 * (1 + 2 * int.from_bytes(disk[22:24], "little"))
    start = root + int.from_bytes(disk[17:19], "little") * 32
    last = max(
        start
        + (int.from_bytes(disk[i + 26 : i + 28], "little") - 2) * 512
        + int.from_bytes(disk[i + 28 : i + 32], "little")
        for i in range(root, start, 32)
        if disk[i + 11] == 33
    )
    disk[last:] = bytes(len(disk) - last)
    assert disk[510:512] == b"\x55\xaa"
    print(p.name, hex(expected), offset, disk[43:54].decode(), len(disk), flush=True)
    out = Path("build/solos") / name.replace(" ", "-") / chip
    out.mkdir(parents=True, exist_ok=True)
    img = out / "volume.img"
    img.write_bytes(disk)
    sp.run([sys.executable, "pico-drive/check.py", img, out], check=True, stdout=sp.DEVNULL)
    assert (out / "START.HTM").stat().st_size > 512
    return data, disk, out


def preview(source, name):
    song = source
    if source.suffix == ".wav":
        song = Path("build") / (name + ".mp3")
        sp.run(
            [
                "ffmpeg",
                "-v",
                "error",
                "-y",
                "-i",
                source,
                "-codec:a",
                "libmp3lame",
                "-b:a",
                "192k",
                song,
            ],
            check=True,
        )
    pcm = array(
        "h",
        sp.check_output(
            ["ffmpeg", "-v", "error", "-i", song, "-ac", "1", "-ar", "24000", "-f", "s16le", "-"]
        ),
    )
    width = len(pcm) // 144
    peaks = [max(map(abs, pcm[i * width : (i + 1) * width])) for i in range(144)]
    peak = max(peaks)
    assert peak > 400
    return song.read_bytes(), [round(96 * x / peak) for x in peaks], round(len(pcm) / 24000, 2)


with ZipFile("build/miniMIDI-Showcase.zip", "w", ZIP_DEFLATED) as z:
    z.write("../../LICENSE", "Licenses/miniMIDI.txt")
    z.write(art / "First-Light.html", "First-Light.html")
    z.write(art / "ensemble-results.json", "Guides/ensemble-results.json")
    z.write(art / "APC-keys.pdf", "Guides/APC-keys.pdf")
    z.write("build/Ensemble-source.zip", "Ensemble-source.zip")
    checks = []
    tracks = []
    for name, owner, source, pattern, guide, notice in performances:
        audio, peaks, duration = preview(source, name)
        mp3 = "Audio/" + name + ".mp3"
        z.writestr(mp3, audio)
        pair = []
        first = None
        for board, chip, folder in [
            ("pico", "rp2040", "Pico RP2040"),
            ("pico2", "rp2350-arm-s", "Pico 2 RP2350"),
        ]:
            p = Path(str(pattern).format(board, chip.split("-")[0]))
            data, disk, drive = verify(p, chip, name)
            if first is None:
                first = disk
                manifest = drive / "VERSION.TXT"
                z.write(manifest, "Editors/" + name + "/VERSION.TXT")
                for row in manifest.read_text().splitlines():
                    _, asset = row.split()
                    z.write(drive / asset, "Editors/" + name + "/" + asset)
            else:
                assert first == disk, (name, "different drives")
            outfile = folder + "/" + p.name
            z.writestr(outfile, data)
            checks.append(sha256(data).hexdigest() + "  " + outfile)
            pair.append(outfile)
        ref = "Guides/" + name + guide.suffix
        z.write(guide, ref)
        z.write(notice, "Licenses/" + name + notice.suffix)
        tracks.append([name, owner, mp3, peaks, duration, pair, ref])
    html = Path("ensemble/showcase.html").read_text().replace("/*TRACKS*/ null", json.dumps(tracks))
    assert "/*TRACKS*/" not in html
    z.writestr("START.html", decorate(html, "tour"))
    z.writestr("SHA256SUMS.txt", "\n".join(checks) + "\n")
