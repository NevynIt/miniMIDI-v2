"""Read-only preprocessor replay of exact native compile DB commands (no build outputs)."""
import hashlib,json,re,sys,shlex,subprocess
from pathlib import Path
j,s=map(Path,sys.argv[1:])
def sha(p):
    return hashlib.sha256(Path(p).read_bytes()).hexdigest()
m=j/'src/firmware/modules/usb_device'
cfg=m/'tusb_config.h'
want={'CFG_TUSB_MCU':'OPT_MCU_RP2040','CFG_TUSB_OS':'OPT_OS_PICO','OPT_OS_PICO':'5',
      'CFG_TUSB_RHPORT0_MODE':'(OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)',
      'CFG_TUD_ENDPOINT0_SIZE':'64','CFG_TUD_CDC':'1','CFG_TUD_MIDI':'1','CFG_TUD_HID':'0',
      'CFG_TUD_AUDIO':'0','CFG_TUD_VENDOR':'0','CFG_TUD_MSC':'0','TUH_RHPORT_MODE':'OPT_MODE_NONE',
      'CFG_TUD_CDC_RX_BUFSIZE':'128','CFG_TUD_CDC_TX_BUFSIZE':'128','CFG_TUD_CDC_EP_BUFSIZE':'64',
      'CFG_TUD_MIDI_RX_BUFSIZE':'64','CFG_TUD_MIDI_TX_BUFSIZE':'64','CFG_TUD_MIDI_EP_BUFSIZE':'64',
      'MM1_DEVICE_USE_NATIVE':'1','MM1_USB_BCD_DEVICE':'0x0501'}
db=json.loads((j/'yd/compile_commands.json').read_bytes())
files=[Path(r['file']).resolve() for r in db]
for n in ('usbd.c','usbd_control.c','rp2040_usb.c','dcd_rp2040.c','cdc_device.c','midi_device.c'):
    [one]=[p for p in files if p.name==n]; assert one.is_relative_to(s)
assert not any(p.name in ('backend_fake.c','stdio_usb.c','stdio_uart.c','test_device.c','slice1_golden.c') for p in files)
print('Effective app tusb_config.h',cfg,sha(cfg))
selected=['usb_descriptors.c','backend_tinyusb.c','usbd.c','usbd_control.c','rp2040_usb.c','dcd_rp2040.c','cdc_device.c','midi_device.c']
for n in selected:
    [r]=[r for r in db if Path(r['file']).name==n]; p=Path(r['file']).resolve()
    cmd=shlex.split(r['command'])
    assert cmd[0]=='/usr/bin/arm-none-eabi-gcc'
    assert '-mcpu=cortex-m0plus' in cmd and '-DNDEBUG' in cmd
    clean=[cmd[0]]
    args=iter(cmd[1:])
    for x in args:
        if x in ('-o','-MF','-MT','-MQ'):
            next(args)
        elif x not in ('-c','-MD','-MMD','-MP'):
            clean.append(x)
    pp=subprocess.run(clean+['-E','-dM','-H'],cwd=r['directory'],capture_output=True,check=True,text=True)
    headers=pp.stderr
    hs=[Path(k).resolve() for k in re.findall(r'^\.+ (/[^\n]*tusb_config\.h)$',headers,re.M)]
    assert hs==[cfg],(n,hs)
    macros={k:v.strip() for k,v in re.findall(r'^#define ([A-Z_0-9]+)(?: ([^\n]*))?$',pp.stdout,re.M)}
    assert {k:macros.get(k) for k in want}==want,(n,{k:(macros.get(k),v) for k,v in want.items() if macros.get(k)!=v})
    assert macros['MM1_USB_VID']=='0xCAFE' and macros['MM1_USB_PID']=='0x4009' and macros['MM1_USB_PRODUCT']=='"MiniMIDI V2 Boot1 YD b1v1"'
    print(p,sha(p))
print('\n'.join(f'{k}={v}' for k,v in want.items()))
print('No fake/test, stdio_usb or stdio_uart source in compile database.')
