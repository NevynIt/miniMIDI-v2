"""Audit each standalone release and reassemble its flash payload offline."""
from pathlib import Path
import os,struct,hashlib,subprocess,sys
boards=['r9_weact','waveshare_rp2040_zero','yd163']
names=['WeAct-RP2350B','RP2040-Zero','YD-RP2040']
def check(board,project):
    idx=boards.index(board)
    name=names[idx]
    alt=bool(os.getenv('PROJECT'))
    wd=Path('build')/(('boot-' if alt else '')+board)
    elf=wd/'crossing.elf'
    sym={w[-1]:int(w[0],16) for line in subprocess.check_output(['arm-none-eabi-nm',elf],text=True).splitlines() if len(w:=line.split())==3}
    sizes={w[3]:int(w[1],16) for line in subprocess.check_output(['arm-none-eabi-nm','-S',elf],text=True).splitlines() if len(w:=line.split())==4}
    for key in ('openSong','action','nextBlock','hub_set_config','pio_usb_host_frame','tuh_midi_packet_read_n','tuh_msc_read10','tud_descriptor_configuration_cb','tud_msc_read10_cb','tud_audio_set_itf_cb','read_sd','watchdog_enable','rom_reset_usb_boot','_ZN5mm1646Player6renderEPsj','_ZN5mm1646Player4saveEN5mm1614SinkEm'):
        assert key in sym,key
    free=sym['__StackBottom']-sym['__end__']
    static=sym['__end__']-0x20000000
    assert free>8192 and sym['__StackTop']-sym['__StackBottom']==32768
    assert static+free+32768==(520 if not idx else 264)*1024
    raw=(wd/'crossing.bin').read_bytes()
    assert name.encode()+b'\0' in raw
    def linked(key):
        start=sym[key]-0x10000000
        return raw[start:start+sizes[key]]
    assert linked('_ZL5bytes')==project
    config=linked('_ZL6config')
    assert config[:2]==bytes([9,2]) and config[4]==8 and int.from_bytes(config[2:4],'little')==len(config)==424
    (wd/'descriptor').write_bytes(config)
    uf=(wd/'crossing.uf2').read_bytes()
    if not idx and struct.unpack_from('<I',uf,28)[0]==0xe48bff57:
        assert struct.unpack_from('<II',uf,8)==(0xa000,0x10ffff00)
        uf=uf[512:]
    pages=len(uf)//512
    assert len(uf)%512==0 and pages*256<=((2 if idx else 16)<<20)
    data=bytearray()
    for j in range(pages):
        block=uf[512*j:512*j+512]
        assert struct.unpack_from('<8I',block)==(0xa324655,0x9e5d5157,0x2000,0x10000000+j*256,256,j,pages,0xe48bff56 if idx else 0xe48bff59)
        assert struct.unpack_from('<I',block,508)[0]==0xab16f30
        data+=block[32:288]
    assert data[:len(raw)]==raw and 0<=len(data)-len(raw)<256
    out=Path('build/alternate' if alt else 'build/release')/name
    out.mkdir(exist_ok=True,parents=True)
    f=out/(name+'-Crossing-v1.uf2')
    f.write_bytes(uf)
    print(name,board,'standalone',pages,'pages',len(raw),'raw bytes',len(project),'MMP1 bytes')
    print('static SRAM',static,'player',sizes['_ZL6player'],'rig',sizes['_ZL3rig'],'takes',sizes['_ZL5takes'],'stack 32768, gap',free)
    print(hashlib.sha256(uf).hexdigest(),f.name)
if __name__=='__main__':check(sys.argv[1],Path(sys.argv[2]).read_bytes())
