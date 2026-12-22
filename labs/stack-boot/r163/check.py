"""Offline standalone artifact audit. Nothing sends to a port."""
from pathlib import Path
import struct,hashlib,subprocess,sys
root=Path('build')
out=root/'artifacts'
out.mkdir(exist_ok=True)
for i,(board,label) in enumerate(zip(['waveshare_rp2040_pizero','r9_weact','waveshare_rp2040_zero','yd163'],['RP2040-PiZero','WeAct-RP2350B','RP2040-Zero','YD-RP2040'])):
    if sys.argv[1:] and board not in sys.argv[1:]: continue
    path=root/board/'io163'
    raw=path.with_suffix('.bin').read_bytes()
    uf=path.with_suffix('.uf2').read_bytes()
    assert len(uf)%512==0 and label.encode()+b'\0' in raw
    # Match R80 unpartitioned ARM-S policy. Drop SDK E10 helper targeting last sector.
    if i==1 and struct.unpack_from('<I',uf,28)[0]==0xe48bff57:
        assert struct.unpack_from('<II',uf,8)==(0xa000,0x10ffff00)
        uf=uf[512:]
    pages=len(uf)//512
    assert pages*256<=([16,16,2,2][i]<<20)
    data=bytearray()
    for j in range(pages):
        block=uf[512*j:512*j+512]
        assert struct.unpack_from('<8I',block)==(0xa324655,0x9e5d5157,0x2000,0x10000000+j*256,256,j,pages,0xe48bff59 if i==1 else 0xe48bff56)
        assert struct.unpack_from('<I',block,508)[0]==0xab16f30
        data+=block[32:288]
    assert data[:len(raw)]==raw and 0<=len(data)-len(raw)<256
    name=label+'-IO163.uf2'
    (out/name).write_bytes(uf)
    syms={w[3]:(int(w[0],16),int(w[1],16)) for line in subprocess.check_output(['arm-none-eabi-nm','-S',str(path)+'.elf'],text=True).splitlines() if len(w:=line.split())==4}
    for key in ['hub_set_config','pio_usb_host_frame','tuh_midi_packet_read_n','tuh_msc_read10','tud_descriptor_configuration_cb','tud_msc_read10_cb','tud_audio_set_itf_cb','read_sd','watchdog_enable','rom_reset_usb_boot']:
        assert key in syms,key
    address,size=syms['_ZL6config'];k=address-0x10000000
    cfg=raw[k:k+size]
    assert cfg[:2]==bytes([9,2]) and cfg[4]==8 and int.from_bytes(cfg[2:4],'little')==size
    (root/f'config{i}').write_bytes(cfg)
    limits={w[2]:int(w[0],16) for line in subprocess.check_output(['arm-none-eabi-nm',str(path)+'.elf'],text=True).splitlines() if len(w:=line.split())==3}
    end=limits['__end__']
    free=limits['__StackLimit']-end
    assert free>0 and limits['__StackTop']-limits['__StackLimit']==8192
    assert limits['__StackTop']==0x20000000+(520 if i==1 else 264)*1024
    print(board,'static',end-0x20000000,'unallocated',free,'stack banks 8192 B')
    print(name,len(raw),'bytes',pages,'pages','Ports',syms['_ZL2io'][1],hashlib.sha256(uf).hexdigest())
