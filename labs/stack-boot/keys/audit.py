from pathlib import Path
import struct,hashlib,subprocess
b=Path('build/work/fw')
sym={v[-1]:int(v[0],16) for line in subprocess.check_output(['arm-none-eabi-nm',b/'crossing.elf'],text=True).splitlines() if len(v:=line.split())==3}
for n in 'hcd_init dcd_init pio_usb_device_init pio_usb_device_task hub_set_config tuh_midi_packet_read_n tuh_msc_read10 audio_iso ws_slot watchdog_enable rom_reset_usb_boot'.split():
 assert n in sym,n
assert 'pio_usb_host_frame' not in sym and 'read_sd' not in sym
raw=(b/'crossing.bin').read_bytes()
off=sym['_ZL6config']-0x10000000
n=struct.unpack_from('<H',raw,off+2)[0]
cfg=raw[off:off+n]
import os
solo=bool(os.getenv("CDC_ONLY"))
assert cfg[4]==(2 if solo else 4)
assert bytes([9,4,0,0,1,2,2,0]) in cfg and bytes([10,0,0]) in cfg
i=0
while i<n:
 assert cfg[i]>=2
 i+=cfg[i]
assert i==n
uf=(b/'crossing.uf2').read_bytes()
if struct.unpack_from('<I',uf,28)[0]==0xe48bff57:
 assert struct.unpack_from('<II',uf,8)==(0xa000,0x10ffff00)
 uf=uf[512:]
pages=len(uf)//512
assert len(uf)%512==0 and pages*256<=2097152
data=bytearray()
for j in range(pages):
 block=uf[512*j:512*j+512]
 assert struct.unpack_from('<8I',block)==(0xa324655,0x9e5d5157,0x2000,0x10000000+j*256,256,j,pages,0xe48bff59)
 assert struct.unpack_from('<I',block,508)[0]==0xab16f30
 data+=block[32:288]
assert data[:len(raw)]==raw and 0<=len(data)-len(raw)<256
out=Path('build/WS34641-Lua-CDC.uf2' if solo else 'build/WS34641-Lua.uf2')
out.write_bytes(uf)
print('RP2350 ARM',pages,'pages',len(raw),'flash bytes, SRAM static',sym['__end__']-0x20000000,'gap',sym['__StackBottom']-sym['__end__'],'stack',sym['__StackTop']-sym['__StackBottom'],'PIO descriptor',n,'B')
print(hashlib.sha256(uf).hexdigest(),out.name)
