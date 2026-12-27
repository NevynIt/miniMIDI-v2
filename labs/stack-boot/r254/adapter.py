"""Virtual SWD and local runtime. R236 Unicorn layout, independent RAM per worker."""
import json,struct,subprocess
from pathlib import Path
from unicorn import UcError,Uc,UC_ARCH_ARM,UC_MODE_THUMB,UC_MODE_MCLASS,arm_const as arm
from encode import encode,word
from hashlib import sha256

def require(ok,stage):
    if not ok:
        raise IOError(stage)

class Worker:
    def __init__(self,uid,path):
        self.uid=uid
        self.im=json.loads(path.read_text())
        require(self.im['cpu']=='cortex-m33','cpu')
        self.plan=encode(self.im)
        self.base=self.im['base']
        self.stub=Path('build/stage.bin').read_bytes()
        self.sym={v[2]:int(v[0],16) for line in subprocess.check_output(
            ['arm-none-eabi-nm','build/stage.elf'],text=True).splitlines() if len(v:=line.split())==3}
        self.swd=0
        self.live=False
        self.fail=''
        self.cpu=None

    def debug(self,stage):
        self.swd+=1
        if self.fail==stage:
            self.fail=''
            raise IOError(stage+' refused')

    def halt(self):
        self.debug('halt')
        self.live=False

    def reset(self):
        require(not self.live,'live')
        self.debug('reset')
        c=self.cpu=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
        c.ctl_set_cpu_model(arm.UC_CPU_ARM_CORTEX_M33)
        c.mem_map(self.base,4096)
        c.mem_write(self.base,b'\xa7'*4096)
        c.mem_map(0x20030000,16384)

    def copy(self):
        require(not self.live,'live')
        self.debug('copy')
        for address,data in [(0x20030000,self.stub),(0x20031100,self.plan)]:
            self.cpu.mem_write(address,data)
            if self.fail=='verify':
                self.fail=''
                self.cpu.mem_write(address,b'BAD')
            require(self.cpu.mem_read(address,len(data))==data,'readback mismatch')

    def call(self,name,*args):
        c=self.cpu
        for i,v in enumerate(args[:4]):c.reg_write(arm.UC_ARM_REG_R0+i,v)
        c.mem_write(0x20033f00,word(*args[4:]) or word(0))
        c.reg_write(arm.UC_ARM_REG_SP,0x20033f00)
        c.reg_write(arm.UC_ARM_REG_LR,0x20031f01)
        try:
            c.emu_start(self.sym[name]|1,0x20031f00,count=50000)
        except UcError as ex:
            raise IOError("emulator fault") from ex
        require(c.reg_read(arm.UC_ARM_REG_PC)==0x20031f00,'timeout')
        return c.reg_read(arm.UC_ARM_REG_R0)

    def zero(self):
        require(not self.live,'live')
        self.debug('stage')
        require(self.call('mm_init',0x20031040,self.base,13)==1,'arena')
        require(self.call('prepare236',0x20031000,0x20031100,0x20031040,self.base,8)==0,'prepare')
        for r in self.im['copy'].values():
            require(self.cpu.mem_read(r['address'],r['bytes']).hex()==r['hex'],'section')
        for name,r in self.im['zero'].items():
            if name!='table':
                require(not any(self.cpu.mem_read(r['address'],r['bytes'])),'zero')
        for r in self.im['bind']:
            require(self.cpu.mem_read(r['address'],4).hex()==r['hex'],'bind')

    def init(self):
        self.debug('init')
        for phase in (2,3):
            require(self.call('advance236',0x20031000,phase)==0,'init')

    def start(self,epoch,frame):
        self.debug('start')
        require(self.call('advance236',0x20031000,4)==0,'start')
        self.live=True
        self.epoch=epoch
        self.first=frame

    def runtime(self,frame,event):
        require(self.live and frame>=self.first,'stopped')
        b=0x20031800
        self.cpu.mem_write(b,struct.pack('<QIIII3B',frame,48000,32,b+24,int(bool(event)),event,60,90))
        require(self.call('run236',0x20031000,b)==32,'block')
        return struct.unpack('<32i',self.cpu.mem_read(self.im['symbols']['A'],128))

    def digest(self):
        return sha256(self.cpu.mem_read(self.base,4096)+self.cpu.mem_read(0x20030000,16384)).hexdigest()
