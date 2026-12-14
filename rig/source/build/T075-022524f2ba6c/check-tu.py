from hashlib import sha256
import re, json,shlex,sys
from pathlib import Path
j=Path(sys.argv[1]).resolve(); t=j/"tinyusb-pcm1"; m=j/"src/firmware/modules/usb_device/pcm1g"; cc=j/"evidence/tu"
paths=[t/"src/device/usbd.c", t/"src/device/usbd_control.c",t/"src/portable/raspberrypi/rp2040/dcd_rp2040.c",t/"src/portable/raspberrypi/rp2040/rp2040_usb.c",t/"src/class/audio/audio_device.c",m/"native_ep0.c",m/"backend_tinyusb.c"]
pin={t/"src/device/dcd.h":"7e80db0dbad236488fb1466a8d38adbcf10cd415ab0cc53fbe51a60d0b1d361c",m/"pcm1g_native_hooks.h":"34328c5198e00ee13512b0f43a7810cece4bf9d2d67c5b1951d968b9f88cddca",m/"tusb_config.h":"7e4c100532c3811be9c713cbcae0da4fb78e9fe3b297b1e92eb5fb5ff6632dbc"}
for p,s in pin.items():
    assert sha256(p.read_bytes()).hexdigest()==s
    print("header",p,s)
expected={"CFG_TUSB_CONFIG_FILE":'"'+str(m/"tusb_config.h")+'"',"CFG_TUSB_OS":"OPT_OS_PICO","OPT_OS_PICO":"5","CFG_TUSB_MCU":"OPT_MCU_RP2040","CFG_TUSB_RHPORT0_MODE":"(OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)","TUD_RHPORT_MODE":"(CFG_TUSB_RHPORT0_MODE)","TUH_RHPORT_MODE":"OPT_MODE_NONE","OPT_MODE_NONE":"0x0000","CFG_TUD_ENDPOINT0_SIZE":"64","CFG_TUD_AUDIO":"1","CFG_TUD_AUDIO_ENABLE_EP_IN":"1","CFG_TUD_AUDIO_ENABLE_EP_OUT":"0","CFG_TUD_AUDIO_ENABLE_ENCODING":"0","CFG_TUD_AUDIO_ENABLE_FEEDBACK_EP":"0","CFG_TUD_AUDIO_EP_IN_FLOW_CONTROL":"0","CFG_TUD_AUDIO_FUNC_1_DESC_LEN":"118","CFG_TUD_AUDIO_FUNC_1_N_AS_INT":"1","CFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ":"64","CFG_TUD_AUDIO_FUNC_1_EP_IN_SZ_MAX":"96","CFG_TUD_AUDIO_FUNC_1_EP_IN_SW_BUF_SZ":"192","CFG_TUD_HID":"0","CFG_TUD_CDC":"0","CFG_TUD_MIDI":"0","CFG_TUD_VENDOR":"0","TUP_DCD_EDPT_ISO_ALLOC":""}
for i,p in enumerate(paths):
    stem=cc/f"{i:02d}-{p.name}"; read=lambda suf:Path(str(stem)+suf).read_text()
    q=json.loads(read(".json")); assert q["source"]==str(p) and q["sha256"]==sha256(p.read_bytes()).hexdigest()
    macros=dict(re.findall(r"^#define ([A-Z_0-9]+)(?: ([^\n]*))?$",read(".macros"),flags=re.M))
    for k,v in expected.items(): assert macros.get(k)==v,(p,k,macros.get(k))
    observed=read(".i.stderr")
    resolved={}
    for px in pin:
        links={Path(x[1]).resolve() for ln in observed.splitlines() if len(x:=ln.split())==2 and set(x[0])=={"."} and Path(x[1]).name==px.name}
        if px.name in {"dcd.h","pcm1g_native_hooks.h"} and p.name=="audio_device.c":
            assert not links,(p,px,links)
        else:
            assert links=={px},(p,px,links)
        resolved[px.name]=bool(links)
    cmd=q["compile"]["command"]
    assert "CFG_TUSB_CONFIG_FILE" in cmd and str(m/"tusb_config.h") in cmd
    argv=shlex.split(cmd); obj=(Path(q["compile"]["directory"])/argv[argv.index("-o")+1])
    assert obj.exists()
    print(p, "source SHA",q["sha256"],"object SHA",sha256(obj.read_bytes()).hexdigest(),"headers",resolved)
    if p.name=="dcd_rp2040.c":
        assert macros["FORCE_VBUS_DETECT"]=="1"
    if p.name=="usbd.c":
        assert macros["CFG_TUD_TASK_QUEUE_SZ"]=="16"
    if p.name=="audio_device.c":
        assert macros["USE_LINEAR_BUFFER_TX"]=="1"
print("All seven actual compile commands resolved. Effective values:")
for k,v in expected.items(): print(k,v)
print("Audio private include path exception: stock class TU uses usbd_pvt/tusb, not hook/header directly; effective cfg identical. USE_LINEAR_BUFFER_TX=1; device/FS and host off; FORCE_VBUS_DETECT=1; queue 16 entries.")
