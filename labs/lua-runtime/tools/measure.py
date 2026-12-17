"""Independent image/render and address-space check across linked builds."""

import subprocess as sp
from pathlib import Path
import tempfile

with tempfile.TemporaryDirectory() as d:
    p = Path(d)
    image = p / "orbit.mml"
    sp.run(
        ["build/console", "--cmd", "run /flash/orbit.lua", "--export", image],
        check=True,
    )
    for name in ["build", "build-off"]:
        sp.run(
            [
                name + "/console",
                "--image",
                image,
                "--wav",
                p / (name + ".wav"),
                "3",
                "--cmd",
                "status",
            ],
            check=True,
        )
    a, b = [(p / (name + ".wav")).read_bytes() for name in ["build", "build-off"]]
    assert a == b and any(a[44:])
    # A serial client can deploy to a build without Lua or any storage-specific code.
    stream = (
        "uploadhex /sd/ready\n"
        + image.read_bytes().hex(" ")
        + "\n.end\nload /sd/ready\n"
    )
    log = sp.check_output(
        ["build-off/console", "--batch", "--export", p / "wire.mml"],
        input=stream.encode(),
    )
    assert b"loaded" in log and (p / "wire.mml").read_bytes() == image.read_bytes()
    print("Native terminal accepted the hex upload and restored the original settings")
    print("144,000 PCM16 samples identical with Lua linked and omitted", flush=True)
    # Full path including staged boot and the DSP VM's stateful Echo.
    atlas = p / "atlas.mml"
    src, restored = p / "atlas.wav", p / "encore.wav"
    sp.run(
        [
            "build/console",
            "--cmd",
            "boot /flash/atlas.lua",
            "--export",
            atlas,
            "--wav",
            src,
            "10",
        ],
        check=True,
    )
    sp.run(["build-off/console", "--image", atlas, "--wav", restored, "10"], check=True)
    pcm = src.read_bytes()
    assert (
        pcm == restored.read_bytes() and len(pcm) == 44 + 480000 * 2 and any(pcm[44:])
    )
    print("480,000 Atlas samples identical after boot and Lua-free recall", flush=True)
sp.run(["size", "build-off/console", "build/console"], check=True)
