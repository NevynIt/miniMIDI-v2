import json, shlex, sys, subprocess as sp
from pathlib import Path
j=Path(sys.argv[1]).resolve(); sdk=Path(sys.argv[2]).resolve()
db=json.loads((j/"native/compile_commands.json").read_text())
ts=["src/device/usbd.c","src/device/usbd_control.c","src/portable/raspberrypi/rp2040/dcd_rp2040.c","src/portable/raspberrypi/rp2040/rp2040_usb.c","src/class/audio/audio_device.c","src/class/hid/hid_device.c"]
assert all(Path(d["file"]).name!="ep0obs_test.c" for d in db)
for f in [*(j/"overlay"/t for t in ts),j/"src/ep0obs_native.c",j/"src/ep0obs_trace.c",j/"src/ep0yd_main.c",sdk/"src/rp2_common/pico_runtime_init/runtime_init_clocks.c",sdk/"src/rp2040/boot_stage2/compile_time_choice.S"]:
    matches=[d for d in db if Path(d["file"]).name==f.name]
    assert len(matches)==1 and Path(matches[0]["file"]).resolve()==f
    d=matches[0]
    argv=shlex.split(d["command"])
    output=argv[argv.index("-o")+1]
    obj=Path(d["directory"])/output
    assert obj.exists()
    i=argv.index("-o"); del argv[i:i+2]; argv.remove("-c")
    if f.name=="ep0obs_trace.c":
        print(f, "object", obj.name)
        continue
    macros=sp.check_output(argv+["-E","-dM"], cwd=d["directory"],text=True)
    words=dict((r[0],r[1] if len(r)==2 else "") for ln in macros.splitlines() if ln.startswith("#define ") for r in [ln[8:].split(maxsplit=1)])
    (j/"evidence"/(f.name+".macros")).write_text(macros)
    deps=sp.check_output(argv+["-M"],cwd=d["directory"],text=True)
    assert '"yd_rp2040_4mb"'==words["PICO_BOARD"], (f.name, words.get("PICO_BOARD"))
    if f.name in {"dcd_rp2040.c","rp2040_usb.c","ep0yd_main.c","runtime_init_clocks.c","compile_time_choice.S"}:
        assert str(sdk.parent/"boards/yd_rp2040_4mb.h") in deps, f.name
    if f.name=="compile_time_choice.S":
        assert words["PICO_BOOT_STAGE2_CHOOSE_GENERIC_03H"]=="1" and words["PICO_FLASH_SPI_CLKDIV"]=="4"
        assert "boot2_generic_03h.S" in deps
        print(f,"uses byte-pinned YD header; generic 0x03/SPI clkdiv 4")
        continue
    if f.name=="runtime_init_clocks.c":
        print(f, "SYS_CLK_KHZ="+words["SYS_CLK_KHZ"],"SYS_CLK_HZ="+words["SYS_CLK_HZ"],"clock code custom ROSC unchanged")
        continue
    assert words["CFG_TUSB_OS"]=="OPT_OS_PICO"
    assert words["CFG_TUD_AUDIO"]=="0"
    assert words["CFG_TUD_HID"]=="1"
    assert words["CFG_TUD_ENDPOINT0_SIZE"]=="64"
    assert words["CFG_TUSB_RHPORT0_MODE"]=="(OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)"
    for k in ("CFG_TUD_MIDI","CFG_TUD_CDC","CFG_TUD_VENDOR"):
        assert words[k]=="0"
    if f.name=="dcd_rp2040.c":
        assert words["FORCE_VBUS_DETECT"]=="1"
        print(*(f"{k}={words[k]}" for k in ("FORCE_VBUS_DETECT","USB_BUFF_STATUS_EP0_IN_BITS","USB_BUFF_STATUS_EP0_OUT_BITS","USB_INTR_SETUP_REQ_BITS","USB_INTR_BUS_RESET_BITS","USB_INTS_SETUP_REQ_BITS","USB_INTS_BUS_RESET_BITS","USB_SIE_STATUS_SETUP_REC_BITS","USB_SIE_STATUS_BUS_RESET_BITS","USB_BUF_CTRL_AVAIL","USB_SIE_CTRL_EP0_INT_1BUF_BITS","USB_SIE_CTRL_EP0_DOUBLE_BUF_BITS")))
    if f.name=="ep0yd_main.c":
        assert all(str(sdk/p) in deps for p in ("src/rp2040/hardware_structs/include/hardware/structs/rosc.h","src/rp2040/pico_platform/include/pico/platform.h"))
        print(*(f"{k}={words[k]}" for k in ("ROSC_BASE","ROSC_RANDOMBIT_OFFSET","ROSC_RANDOMBIT_BITS","ROSC_STATUS_OFFSET","ROSC_STATUS_ENABLED_BITS","ROSC_STATUS_STABLE_BITS")))
    if f.name=="audio_device.c":
        assert not sp.check_output(["arm-none-eabi-nm","--defined-only",str(obj)]).strip()
    if f.name in {Path(t).name for t in ts[:4]}|{"ep0obs_native.c","ep0yd_main.c"}:
        for inc in (j/"src/tusb_config.h",j/"src/ep0obs_native.h",j/"overlay/src/device/dcd.h"):
            assert str(inc) in deps,(f.name,inc)
    print(f, "Pico OSAL/Audio=0/HID=1/EP0=64, object", obj.name)
