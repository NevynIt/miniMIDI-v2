import os
import subprocess
from pathlib import Path
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_MCLASS, UC_MODE_THUMB, arm_const as arm
from linker import *

src=Path(os.getenv('R213','/mnt/data/Firmware/R213'))
assert (src/'REVISION').read_text().strip()=='5da3a0b6a82b13512d4db3f404324a6fb714a1c7'
subprocess.run(['sha256sum','-c','--quiet','SHA256SUMS'],cwd=src,check=True)
root=src/'r213'
package=(root/'pulse.json').read_bytes()
gold=list(map(int,(root/'golden.txt').read_text().split()))
out=Path('out')
out.mkdir(exist_ok=True)


def tool(cmd,*args):
    return subprocess.check_output(['arm-none-eabi-'+cmd,*args],text=True)


def oracle(image,name):
    cpu=image['cpu']
    elf=out/(name+'.elf')
    ld=out/'map.ld'
    script='SECTIONS {\n'
    for k,s in {**image['copy'],'.bss':image['zero']['.bss']}.items():
        script+=f"{k} 0x{s['address']:x} : {{ *({k}) }}\n"
    ld.write_text(script+'}\n')
    flags=['-DDIRECT'] if image['mode']=='direct' else []
    tool('gcc','-mcpu='+cpu,'-mthumb',*flags,'-c','port.S','-o',out/'port.o')
    tool('ld','-T',ld,*(['--defsym=sink234='+str(image['symbols']['sink234'])] if flags else []),
         root/'out'/(cpu+'-voice.o'),root/'out'/(cpu+'-envelope.o'),out/'port.o','-o',elf)
    for k,s in image['copy'].items():
        tool('objcopy','-O','binary','-j',k,elf,out/'piece')
        assert (out/'piece').read_bytes()==bytes.fromhex(s['hex']),k
    for line in tool('readelf','-Ws',elf).splitlines():
        fields=line.split()
        if 'GLOBAL' in fields:
            assert int(fields[1],16)==image['symbols'][fields[-1]],line


def emulate(im):
    cpu=im['cpu']
    c=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
    c.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_M0 if cpu=='cortex-m0plus' else arm.UC_CPU_ARM_CORTEX_M33)
    base=im['base']
    c.mem_map(base,8192)
    c.mem_write(base,b'\xa7'*8192)
    def write(s):
        c.mem_write(s['address'],bytes.fromhex(s['hex']) if s['hex'] else bytes(s['bytes']))
    for k in ('copy','zero'):
        for s in im[k].values():write(s)
    for b in im['bind']:write(b)
    sy=im['symbols']
    def call(name):
        for reg,val in [(arm.UC_ARM_REG_R0,sy['state']),(arm.UC_ARM_REG_R1,base+2048),
                        (arm.UC_ARM_REG_R2,sy.get('table',0)),(arm.UC_ARM_REG_LR,base+4097),
                        (arm.UC_ARM_REG_SP,base+8192)]:
            c.reg_write(reg,val)
        c.emu_start(sy[name],base+4096,count=20000)
        assert c.reg_read(arm.UC_ARM_REG_PC)==base+4096
        return c.reg_read(arm.UC_ARM_REG_R0)
    call('init213')
    trace=[]
    for i in range(4):
        if i==2 and im['bind']:write(bind(im,'B'))
        dest=('A' if i<2 else 'B') if im['bind'] else ('A' if sy['sink234']==sy['A'] else 'B')
        other=sy['B' if dest=='A' else 'A']
        prev=c.mem_read(other,128)
        c.mem_write(base+2048,struct.pack('<QIIII3B',i*32,48000,32,base+2072,1-i%2,144 if i==0 else 128,60,90))
        assert call('port234')==32
        samples=list(struct.unpack('<32i',c.mem_read(sy[dest],128)))
        assert samples==gold[32*i:32*i+32] and c.mem_read(other,128)==prev
        trace.append(dict(port=dest,pcm=samples))
    assert c.mem_read(sy['blocks213'],4)==word(4)
    call('stop213')
    assert not any(c.mem_read(sy['state'],140))
    for s in im['copy'].values():assert c.mem_read(s['address'],s['bytes']).hex()==s['hex']
    return trace


def reject(fn,*args):
    try:fn(*args)
    except ValueError:return
    raise AssertionError('accepted')


traces={}
for cpu in ['cortex-m0plus','cortex-m33']:
    for mode in PORT:
        for base in [0x20001000,0x20018000]:
            name=f'{cpu}-{mode}-{base:x}'
            args=package,cpu,mode,base
            im=link(*args)
            assert link(*args,im['bytes'])==im
            reject(link,*args,im['bytes']-1)
            oracle(im,name)
            trace=emulate(im)
            alt=link(*args,sink='B')
            assert (im['copy']==alt['copy'])==(mode=='context')
            if mode=='direct':
                reject(bind,im,'B')
                oracle(alt,name+'B')
                emulate(alt)
            else:
                reject(bind,im,'Z')
                assert alt==dict(im,bind=[bind(im,'B')])
            (out/(name+'.json')).write_text(json.dumps(im,indent=2)+'\n')
            traces[name]=dict(image=im,trace=trace)
            print(name,im['bytes'],''.join(t['port'] for t in trace),'ELF + 128 PCM exact')
reject(link,package+b'x',cpu,mode,base)
reject(link,package,cpu,mode,base+1)
reject(branch,1<<24)
reject(fix,'R_ARM_THM_CALL',base,base+4,-4)
reject(resolve,[{'a':0}],['b'])
reject(resolve,[{'a':1},{'a':3}],[])
reject(startup,{'a':['b'],'b':['a']})
assert startup({'b':['a'],'a':[]})==['a','b']
# Two independent objects export Thumb entries and import one another's pointers.
for a,b in [('left','right'),('right','left')]:
    tool('gcc','-mthumb','-mcpu=cortex-m0plus','-DSELF='+a,'-DPEER='+b,
         '-c','cycle.S','-o',out/(a+'.o'))
    assert 'R_ARM_ABS32' in tool('readelf','-Wr',out/(a+'.o'))
    tool('objcopy','-O','binary','-j','.cycle',out/(a+'.o'),out/(a+'.raw'))
pairs=[('left','right'),('right','left')]
sym=resolve([{a:base+8*i+1} for i,(a,b) in enumerate(pairs)],[b for a,b in pairs])
linked=b''.join((out/(a+'.raw')).read_bytes()[:4]+fix('R_ARM_ABS32',base+8*i+4,sym[b],0)
                for i,(a,b) in enumerate(pairs))
tool('ld','--section-start=.cycle='+hex(base),'-e','left',out/'left.o',out/'right.o','-o',out/'cycle.elf')
tool('objcopy','-O','binary','-j','.cycle',out/'cycle.elf',out/'cycle.bin')
assert (out/'cycle.bin').read_bytes()==linked
print('two-way Thumb pointers',linked.hex(),'ELF exact, init cycle refused')
Path('link234.html').write_text(Path('page.in').read_text().replace('TRACE_DATA',json.dumps(traces)))
