"""Offline R234 Pulse audit. Only reviewed compiler outputs have loop contracts."""
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import unicorn as u
from unicorn import arm_const as arm

ROOT=Path(os.environ.get('R234','/mnt/data/Firmware/R234'))
PIN='24103cd7a57a4162e0ccd9c5eeb0146300e24f9f81f7241902104927ab1fea1f'
ENTRIES=('port234','pulse213','envelope')
MODELS={'cortex-m0plus':arm.UC_CPU_ARM_CORTEX_M0,'cortex-m33':arm.UC_CPU_ARM_CORTEX_M33}


def check(condition,reason):
    if not condition:
        raise ValueError(reason)


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def verify():
    check(sha(ROOT/'SHA256SUMS')==PIN,'unreviewed inputs')
    subprocess.run(['sha256sum','-c','--quiet','SHA256SUMS'],cwd=ROOT,check=True)
    check(u.__version__=='2.1.4','emulator version')


def decode(path):
    lines=subprocess.check_output(['arm-none-eabi-objdump','-d',path],text=True)
    code={}
    for line in lines.splitlines():
        m=re.match(r'^([0-9a-f]+):\s+([0-9a-f]{4}(?: [0-9a-f]{4})?)\s+([a-z][.\w]*)\s*(.*)',line)
        if m:
            pc=int(m[1],16)
            code[pc]=(pc+len(m[2].replace(' ',''))//2,m[3].split('.')[0],m[4])
    return code


def contract(im):
    s=im['symbols']
    m0=im['cpu']=='cortex-m0plus'
    p=s['pulse213']-1
    e=s['envelope']-1
    w=s['port234']-1
    return {(p+(108 if m0 else 110),p+(72 if m0 else 66)):4,
            (p+(156 if m0 else 148),p+(68 if m0 else 62)):31,
            (e+(54 if m0 else 50),e+(16 if m0 else 12)):31,
            (w+24,w+18):31}


def graph(code,im):
    entries=[im['symbols'][k]-1 for k in ENTRIES]
    cuts=contract(im)
    found=set()
    calls={}
    seen=set()
    visiting=set()

    def visit(pc):
        check(pc in code,'unknown target')
        check(pc not in visiting,'unbounded cycle')
        if pc in seen:return
        visiting.add(pc)
        nxt,op,args=code[pc]
        edges=[nxt]
        if op in ('pop','ldmia') and 'pc' in args:
            edges=[]
        elif op in ('bx','blx'):
            raise ValueError('unknown target')
        elif op in ('bl','b','bne','beq','bhi','bcc','bls','cbz'):
            dst=int(args.split('<')[0].strip().split()[-1],16)
            if op=='bl':
                check(dst!=pc and dst not in visiting,'recursion')
                calls[pc]=dst
            if op=='b':edges=[]
            edges.append(dst)
        elif args.startswith('pc,'):
            raise ValueError('unknown target')
        for dst in edges:
            if (pc,dst) in cuts:
                found.add((pc,dst))
                check(dst in visiting or dst in seen or dst in code,'loop target')
                continue
            visit(dst)
        visiting.remove(pc)
        seen.add(pc)

    # Explore loop bodies as additional roots after cutting reviewed edges.
    visit(entries[0])
    for _,dst in cuts:visit(dst)
    check(found==cuts.keys(),'loop contract')
    check(sorted(calls.values())==sorted(entries[1:]),'call contract')
    return seen,calls,cuts


def run(im,code,plan,events,level,gate,cap=8192,flash=False):
    check(len(events)<=4,'event cap')
    check(0<=level<=2048 and gate in (0,1),'state')
    allowed,calls,cuts=plan
    s=im['symbols']
    base=im['base']
    sp=base+8192
    end=base+4096
    c=u.Uc(u.UC_ARCH_ARM,u.UC_MODE_THUMB|u.UC_MODE_MCLASS)
    c.ctl_set_cpu_model(MODELS[im['cpu']])
    c.mem_map(base,8192)
    regions=[]
    for group in ('copy','zero'):
        for name,r in im[group].items():
            addr=r['address']
            size=r['bytes']
            if r['hex']:c.mem_write(addr,bytes.fromhex(r['hex']))
            regions.append((addr,addr+size,name,name in ('state','A','B','.bss')))
    for b in im['bind']:c.mem_write(b['address'],bytes.fromhex(b['hex']))
    if flash:
        c.mem_map(0x10000000,4096)
        site=next(r['site'] for r in im['relocations'] if r['symbol']=='.rodata')
        c.mem_write(site,struct.pack('<I',0x10000000))
    c.mem_write(s['state'],struct.pack('<III',0,level,gate))
    block=base+2048
    c.mem_write(block,struct.pack('<QIIII',0,48000,32,block+24,len(events))+b''.join(events))
    regions.extend([(block,block+24+3*len(events),'input',False),(sp-256,sp,'stack',True)])
    for reg,val in [(arm.UC_ARM_REG_SP,sp),(arm.UC_ARM_REG_LR,end|1),(arm.UC_ARM_REG_R0,s['state']),
                    (arm.UC_ARM_REG_R1,block),(arm.UC_ARM_REG_R2,s.get('table',0))]:
        c.reg_write(reg,val)
    pcs=[]
    memory=[]
    loops=Counter()
    invoked=Counter()
    def step(cpu,pc,size,user):
        check(pc in allowed,'unknown PC')
        check(len(pcs)<cap,'instruction cap')
        if pcs:
            edge=(pcs[-1],pc)
            if edge in cuts:
                loops[edge]+=1
                check(loops[edge]<=cuts[edge],f'loop cap {edge} {loops[edge]}')
        if pc in calls:
            invoked[pc]+=1
            check(invoked[pc]==1,'call cap')
        pcs.append(pc)
        if im["cpu"]=="cortex-m33" and pc==base+0xf6 and user is None and not restarting[0]:
            cpu.emu_stop()

    def access(cpu,kind,addr,size,value,user):
        write=kind==u.UC_MEM_WRITE
        for start,limit,name,writable in regions:
            if start<=addr and addr+size<=limit:
                check(not write or writable,'protected write')
                memory.append([len(pcs)-1,'W' if write else 'R',addr,size,name])
                return
        raise ValueError('outside declared SRAM')
    c.hook_add(u.UC_HOOK_CODE,step)
    c.hook_add(u.UC_HOOK_MEM_READ|u.UC_HOOK_MEM_WRITE,access)
    c.hook_add(u.UC_HOOK_MEM_INVALID,access)
    restarting=[False]
    c.emu_start(s["port234"],end,timeout=500000)
    while c.reg_read(arm.UC_ARM_REG_PC)==base+0xf6:
        pcs.pop()
        restarting[0]=True
        c.emu_start((base+0xf6)|1,end,count=1)
        restarting[0]=False
        c.emu_start(c.reg_read(arm.UC_ARM_REG_PC)|1,end,timeout=500000)
    check(c.reg_read(arm.UC_ARM_REG_PC)==end and c.reg_read(arm.UC_ARM_REG_R0)==32,'return')
    check(invoked.keys()==calls.keys(),'missing call')
    check(sorted(loops.values())==sorted([31]*3+([len(events)] if events else [])),'trip count')
    stack=sp-min(m[2] for m in memory if m[4]=='stack')
    pcm=struct.unpack('<32i',c.mem_read(s['A'],128))
    for msg in events:
        if msg[0]&240==144:gate=int(bool(msg[2]))
        if msg[0]&240==128:gate=0
    for i,x in enumerate(pcm):
        level=min(2048,level+32) if gate else max(0,level-1)
        check(x==([0,3000][i//16]*level>>11),'PCM')
    check(c.mem_read(s["state"],12)==struct.pack("<III",32,level,gate),"state")
    check(c.mem_read(s["state"]+12,128)==c.mem_read(s["A"],128),"port")
    check(c.mem_read(s["blocks213"],4)==struct.pack("<I",1),"block count")
    return dict(pcs=pcs,memory=memory,stack=stack,instructions=len(pcs),events=len(events))
