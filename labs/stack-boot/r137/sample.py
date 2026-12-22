"""Read-only, bounded FAT32 proof for the verified partition layout."""
from collections import Counter
import hashlib
from board import console, verify, cmd, require


def uint(b, offset, length=4):
    return int.from_bytes(b[offset:offset+length], 'little')


class Card:
    def __init__(self, port):
        self.port = port
        self.budget = 1024
        mbr = self.read(0)
        require(mbr[510:] == b'\x55\xaa' and mbr[450] in (11,12), 'Expected FAT32 MBR')
        first = uint(mbr,454)
        v = self.read(first)
        require(uint(v,11,2)==512 and v[82:87]==b'FAT32' and v[13]>0,'FAT32 BPB')
        self.root = uint(v,44)
        self.fat = first + uint(v,14,2)
        self.base = self.fat + v[16]*uint(v,36)
        self.spc = v[13]
        self.limit = (first+uint(v,32)-self.base)//self.spc+2
        print('FAT32',first,self.spc,'sectors/cluster')

    def read(self, lba):
        self.budget -= 1
        require(self.budget>=0 and 0<=lba<=0xffffffff,'Read bounds')
        b = bytes.fromhex(cmd(self.port,f'read {lba}'))
        require(len(b)==512,'Sector length')
        return b

    def sectors(self, c):
        seen = set()
        while c<0xffffff8:
            require(2<=c<self.limit and c not in seen and len(seen)<32,'Cluster chain')
            seen.add(c)
            start = self.base+(c-2)*self.spc
            yield from range(start,start+self.spc)
            c = uint(self.read(self.fat+c//128),c%128*4)&0xfffffff

    def listing(self,c):
        for lba in self.sectors(c):
            data = self.read(lba)
            for i in range(0,512,32):
                d = data[i:i+32]
                if not d[0]:
                    return
                if d[0] in (229,46) or d[11]&8:
                    continue
                kind = 'folder' if d[11]&16 else 'wave' if d[8:11]==b'WAV' else 'other'
                yield kind,uint(d,20,2)*65536+uint(d,26,2),uint(d,28)

    def waves(self,c,depth=0):
        for kind,k,size in self.listing(c):
            if kind=='folder' and depth<8:
                yield from self.waves(k,depth+1)
            elif kind=='wave':
                yield k,size

    def probe(self,k,size):
        chain = self.sectors(k)
        seen = []

        def part(offset,n):
            require(0<=offset<=size-n and n<=2048,'File bounds')
            while len(seen)<(offset+n+511)//512:
                seen.append(next(chain))
            b = b''.join(self.read(s) for s in seen[offset//512:(offset+n+511)//512])
            return b[offset%512:offset%512+n]

        header = part(0,12)
        require(header[:4]==b'RIFF' and header[8:]==b'WAVE','Expected RIFF WAVE')
        pos,fmt = 12,None
        for _ in range(64):
            chunk = part(pos,8)
            n = uint(chunk,4)
            pos += 8
            require(n<=size-pos,'Chunk bounds')
            if chunk[:4]==b'fmt ' and n>=16:
                f = part(pos,16)
                fmt = uint(f,0,2),uint(f,2,2),uint(f,4),uint(f,14,2)
            if chunk[:4]==b'data':
                require(fmt and fmt[0]==1 and n>=4096,'Expected PCM data')
                a = part(pos+2048,2048)
                require(a==part(pos+2048,2048) and any(a),'Re-read mismatch or zero')
                print('PCM',fmt,'data bytes',n,'2 KiB repeated OK')
                return hashlib.sha256(a).digest()
            pos += n+(n&1)
        raise ValueError('Missing data')


if __name__=='__main__':
    with console() as p:
        require('build=Reed137' in verify(p),'Expected Reed137')
        try:
            status = cmd(p,'sd')
            print(status)
            require('ready=1' in status,'Initialization')
            card = Card(p)
            print('Root',dict(Counter(kind for kind,_,_ in card.listing(card.root))))
            waves = card.waves(card.root)
            require(len({card.probe(*next(waves)) for _ in range(3)})==3,'Distinct clips')
        finally:
            print(cmd(p,'off'))
        require(cmd(p,'status')=='SD active=0 ready=0 oe=0','SD outputs')
        verify(p)
