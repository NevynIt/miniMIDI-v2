"""Publish only the deterministic software render. No bench or capture device."""
from pathlib import Path
from array import array
import subprocess,sys,zlib
pcm=Path('build/r112/reference.pcm').read_bytes()
assert len(pcm)==3072000 and zlib.crc32(pcm)==0xcdca5ba3
assert [f'{zlib.crc32(pcm[i:i+384000]):08x}' for i in range(0,len(pcm),384000)]==[
    '4f8af372','8bc647ed','35aad5d5','157fa99e','dac74c78','8b32d1e7','6445e54f','831ce6b8']
samples=array('h',pcm)
if sys.byteorder!='little': samples.byteswap()
peak=[max(map(abs,samples[i:i+24000])) for i in range(0,len(samples),24000)]
print('Envelope peaks per eighth note',peak)
subprocess.run(['ffmpeg','-nostdin','-v','error','-y','-f','s16le','-ar','48000','-ac','2',
    '-i','pipe:0','-map_metadata','-1','-fflags','+bitexact','-codec:a','libmp3lame',
    '-b:a','112k','web/audio/r112.mp3'],input=pcm,check=True)
