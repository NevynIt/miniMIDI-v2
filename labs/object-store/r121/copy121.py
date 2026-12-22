"""One bounded R121 pass on an already verified SRAM build. No flashing."""
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from pathlib import Path
import struct
import time
from bot import attached

def exercise(r, serial, directory, sim, results, patch, zipfile=None):
    expected=(directory/('SIMSTUDIO.img' if sim else 'NIGHTUSB.img')).read_bytes()
    flash=(directory/'drive_image.img').read_bytes()
    serial.timeout=8
    serial.write_timeout=.4
    def command(cmd, **fields):
        line=r.ask(serial,cmd)
        print(cmd,line,flush=True)
        return r.expect(line,**fields)
    command('stat',ready=0,sd_oe=0,audio_oe=0)
    with attached(r.guard,r.ident) as bot:
        bot.describe(0,768)
        bot.ready(1,False)
        delivery=b''.join(bot.blocks(0,lba,32) for lba in range(0,768,32))
        assert delivery==flash
        (results/'MMLAUNCH.img').write_bytes(delivery)
        print('FLASH',sha256(delivery).hexdigest(),flush=True)
        command('enable',ready=1,trees=4,midi=1,bank=32,writes=0,sd_oe=0,audio_oe=0)
        bot.describe(1,32768)
        assert bot.synthetic==sim
        if sim:
            bot.command(1,struct.pack('>BBIBHB',42,0,32767,0,1,0),512,fail=True)
            bot.sense(1,7,39)
            print('WRITE refused 07/27')
        command('fault')
        bot.blocks(1,0,1,fail=True)
        bot.sense(1,3,17)
        print('READ fault 03/11')
        def page_server(action):
            if not sim: return action()
            # Foreground CDC services only page requests. The worker performs
            # literal READ(10) commands on this same device's interface 2.
            serial.timeout=.02
            pages=0
            try:
                with ThreadPoolExecutor(max_workers=1) as pool:
                    operation=pool.submit(action)
                    while not operation.done():
                        r.guard()
                        line=serial.readline()
                        if not line: continue
                        label,i=line.strip().split()
                        assert label==b'PAGE' and 0<=int(i)<1024
                        pos=int(i)*16384
                        assert serial.write(expected[pos:pos+16384])==16384
                        pages+=1
                    print('Pages',pages,flush=True)
                    return operation.result()
            finally:
                serial.timeout=8
        def chunk(lba,count=32):
            start=time.monotonic_ns()
            data=bot.blocks(1,lba,count)
            elapsed=(time.monotonic_ns()-start)//1000
            assert data==expected[lba*512:(lba+count)*512],lba
            return data,elapsed
        page_server(lambda:chunk(0))
        bot.eject(0)
        page_server(lambda:chunk(96))
        bot.eject(0,False)
        bot.eject(1)
        assert bot.blocks(0,0,1)==flash[:512]
        bot.eject(1,False)
        print('eject/load both OK',flush=True)
        durations=[]
        def copy():
            start=time.monotonic()
            image=bytearray()
            for lba in range(0,32768,32):
                data,us=chunk(lba)
                durations.append(us)
                image.extend(data)
                if lba%1024==0:
                    assert bot.blocks(0,0,1)==flash[:512]
                if lba%8192==0:
                    print('copy',lba,round(time.monotonic()-start,3),flush=True)
            print('COPY',len(image),time.monotonic()-start,sha256(image).hexdigest(),flush=True)
            assert image==expected
            return image
        bars,speed=(16,1) if sim else (8,5)
        with r.bravo_port() as bravo:
            r.expect(r.ask(bravo,'stat'),up=1,cut=0,audio_oe=0,running=0)
            r.ask(bravo,'clear')
            try:
                assert r.ask(bravo,f'run {bars} {speed}')=='OK armed'
                start=time.monotonic()
                if not sim:
                    rounds=0
                    while time.monotonic()-start<3.35:
                        for lba in range(96,224,32): chunk(lba)
                        rounds+=1
                        assert bot.blocks(0,0,1)==flash[:512]
                    print('BANK passes',rounds,round(time.monotonic()-start,3))
                else:
                    image=page_server(copy)
                r.pause(max(0,start+.3+bars*2/speed-time.monotonic()))
                state=r.ask(bravo,'stat')
                print(state,flush=True)
                r.expect(state,tx=bars*24,ack=bars*24,running=0,bad=0,wrong=0,audio_oe=0)
                data=command('stat',events=bars*24,misses=0,held=0,pedal=0,pad=0,ready=1,errors=1,timeout=0)
                if not sim: assert int(data['overlap'])>=32
            finally:
                r.ask(bravo,'stop',True)
                r.ask(bravo,'clear',True)
        if not sim: image=copy()
        (results/('SIMSTUDIO.img' if sim else 'NIGHTUSB.img')).write_bytes(image)
        (results/'read-us.txt').write_text(''.join(f'{v}\n' for v in durations))
        command('check',writes=0,lost=0,ready=1,timeout=0,audio_oe=0,sd_oe=0)
        if sim and zipfile:
            from live import live
            live(r,directory,results,zipfile,command)
        bot.eject(1)
        bot.eject(0)
        if sim and not zipfile:
            command('take '+patch,hits=6,drops=0,ok=1)
        command('panic',held=0,pedal=0,pad=0,audio_oe=0,sd_oe=0)
