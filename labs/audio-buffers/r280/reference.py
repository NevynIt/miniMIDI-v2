"""Re-run the two trusted R281 images in a local Cortex-M0 reference."""
import unicorn as u
from unicorn import arm_const as a
import json,struct,sys
from pathlib import Path
B=0x20018000
def reference(v,half=16384,delay=0,gate=True):
    cpu=u.Uc(u.UC_ARCH_ARM,u.UC_MODE_THUMB|u.UC_MODE_MCLASS)
    cpu.ctl_set_cpu_model(a.UC_CPU_ARM_CORTEX_M0)
    cpu.mem_map(B,4096)
    cpu.mem_write(B,Path('/mnt/data/Firmware/R281/build/pulse%d.bin'%v).read_bytes())
    def call(offset):
        for reg,val in [(a.UC_ARM_REG_SP,B+4096),(a.UC_ARM_REG_LR,B+2049),(a.UC_ARM_REG_R0,B+392),(a.UC_ARM_REG_R1,B+1024),(a.UC_ARM_REG_R2,B+788)]:
            cpu.reg_write(reg,val)
        cpu.emu_start(B+offset,B+2048,count=10000)
        assert cpu.reg_read(a.UC_ARM_REG_PC)==B+2048
    call(25)
    samples=[0]*(864+delay)
    for j in range(832,half-delay,32):
        m=(j-832)%2048
        msg={0:(144,60,99),512:(144,60,64),1024:(128,60,0),1536:(144,64,80),1824:(176,123,0)}.get(m)
        if m==1824:call(25)
        cpu.mem_write(B+1024,struct.pack('<6I3B',j+half*v+delay,0,48000,32,B+1048,int(bool(msg)),*(msg or (0,0,0))))
        call(365)
        samples.extend([0]*32 if gate and (1024<=m<1536 or m>=1824) else struct.unpack('<32i',cpu.mem_read(B+532,128)))
    return samples[:half]
def check(file):
    row=json.loads(Path(file).read_text())
    a,c=(row[key]['diag'] for key in 'AC')
    first='try' in file
    fault='fault' in file
    half=8192 if first else 16384
    assert a[:3]==c[:3]==[4660,2*half,0]
    assert not c[8] and a[8]==1<<24
    if not first:assert a[11]==1 and c[11]==7*fault
    previous=[]
    for v in range(2):
        p=reference(v,half,3072 if fault and not v else 0,not first)
        offset={'main2.json':512,'main3.json':1024,'main4.json':1824}.get(file,0)
        assert row['A']['pcm'][v*256:(v+1)*256]==p[864+offset:1120+offset]
        if not first and not fault:
            for j in range(864,half-2048,2048):
                assert any(p[j:j+512]) and any(p[j+512:j+1024])
                assert not any(p[j+1024:j+1536]+p[j+1824:j+2048])
        h=0
        for x in previous+p[:half-3 if first or v else half]:h=(33*h+(x&65535))&0xffffffff
        previous=p[-3:] if first else []
        print(file,v,h,a[6+v],a[5],c[6:8])
        assert h==a[6+v]
if __name__=='__main__':
    for file in sys.argv[1:]:check(file)
