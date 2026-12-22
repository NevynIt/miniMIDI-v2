"""Install only the inspected flash build at the assigned, verified Alpha port."""
from bench import *
import struct

def install():
    authorize()
    file=base/'build/r110/alpha.uf2'
    check(len(sys.argv)==2 and r.digest(file)==sys.argv[1],'provide reviewed flash SHA-256')
    data=file.read_bytes()
    n=len(data)//512-1
    check(len(data)%512==0 and 1<n<2048,'UF2 size')
    for i in range(-1,n):
        expected=(0xa000,0x10ffff00,256,0,2,0xe48bff57) if i<0 else (0x2000,0x10000000+i*256,256,i,n,0xe48bff59)
        at=(i+1)*512
        check(struct.unpack_from('<8I',data,at)==(0xa324655,0x9e5d5157,*expected)
              and struct.unpack_from('<I',data,at+508)==(0xab16f30,),'Alpha UF2')
    with bravo_port() as b:
        expect(ask(b,'stat'),running=0,audio_oe=0,cut=0)
    with desk() as a:
        ask(a,'panic')
        pause(.06)
        if ask(a,'id').startswith('R110 '):
            expect(ask(a,'ui'),panic=1)
            expect(ask(a,'meter'),active=0,held=0)
        expect(ask(a,'iso'),mode=0,alt=0)
        guard()
        a.write(b'BOOTSEL\n')
    wait_path('2e8a','000f')
    check('RP2350' in directed('info','-d'),'ROM identity')
    check(r.digest(file)==sys.argv[1],'image changed')
    print(directed('load','-v',file)[-128:])
    print(directed('verify',file)[-128:])
    print(directed('reboot','-a'))
    with desk() as a:
        print(ask(a,'id'))
        pause(4)
        print(ask(a,'tree'))
        print(ask(a,'state'))
        print(ask(a,'meter'))
if __name__=='__main__':
    install()
