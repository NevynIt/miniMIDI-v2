import os, subprocess as sp, sys, shlex, json, hashlib
from pathlib import Path

src = Path(__file__).resolve().parent
b = Path(os.environ.get("OUT", src.parent / "build/r276")).resolve()
b.mkdir(exist_ok=True, parents=True)
os.chdir(b)
root = Path("/mnt/data/Firmware")
for k in ("R204", "R209", "R271", "R275"):
    sp.run(["sha256sum", "-c", "--quiet", "SHA256SUMS"], cwd=root / k, check=True)
sys.path.insert(0, str(root / "R271"))
from profile import verify, payload

verify()
raw, sym, meta = payload(2)
ref = json.loads((root / "R271/profile.json").read_text())["targets"]["cortex-m33"]
assert meta["sha256"] == ref["sha256"] and [
    sym[k] - meta["base"] for k in ("blocks213", "state", "port234", "table", "A")
] == [348, 380, 353, 776, 520]
Path("pulse.bin").write_bytes(raw)
os.environ["PICO_SDK_PATH"] = "/opt/pico-sdk"
tu = Path("/opt/pico-sdk/lib/tinyusb/src")
sp.run(
    ["cmake", "-GNinja", "-S", src, "-B", "headers", "-DPICO_NO_PICOTOOL=1"], check=True
)
cmd = next(
    x["command"]
    for x in json.load(open("headers/compile_commands.json"))
    if x["file"].endswith("/main.c")
)
flags = shlex.split(cmd)[1:]
flags = flags[: flags.index("-o")]
flags = [
    x
    for x in flags
    if not x.startswith(
        (
            "-DCFG_TUSB_OS",
            "-DLIB_PICO_FIX_RP2040_USB_DEVICE_ENUMERATION",
            "-mfloat",
            "-mfpu",
            "-flto",
        )
    )
]
args = [
    "arm-none-eabi-gcc",
    "-I" + str(src),
    "-I" + str(root / "R209/include"),
    "-I" + str(root / "R204/include"),
    *flags,
    "-DCFG_TUSB_OS=OPT_OS_NONE",
    "-Os",
    "-ffreestanding",
    "-fstack-usage",
    "-fdata-sections",
    "-ffunction-sections",
    "-mfloat-abi=soft",
    "-nostdlib",
    "-Wl,--gc-sections,-u,irq,-Map=ram.map",
    "-T",
    src / "ram.ld",
    src / "main.c",
    root / "R209/comm.c",
]
args.extend(
    tu / (x + ".c")
    for x in [
        "tusb",
        "device/usbd",
        "device/usbd_control",
        "common/tusb_fifo",
        "class/cdc/cdc_device",
        "class/midi/midi_device",
        "class/msc/msc_device",
        "portable/raspberrypi/rp2040/dcd_rp2040",
        "portable/raspberrypi/rp2040/rp2040_usb",
    ]
)
args.extend(["-lc", "-lgcc", "-o", "ram.elf"])
Path("command.txt").write_text(shlex.join(map(str, args)))
sp.run(args, check=True)
sp.run(["arm-none-eabi-size", "ram.elf"], check=True)
sp.run(["arm-none-eabi-objcopy", "-O", "binary", "ram.elf", "ram.bin"], check=True)
