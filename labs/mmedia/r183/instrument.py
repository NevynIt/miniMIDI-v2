"""Instrument only the replay and its simulated USB/SD endpoints in scratch."""
from pathlib import Path
import sys
root = Path(sys.argv[1])
io, common = root/'R163', root/'R164'
# Observe the actual writes of R163's packetizer. Feed the same FAT12 disk
# through the SD driver boundary without opening any real media.
src = (io/'fake.hpp').read_text()
src = src.replace('unsigned tud_audio_write(const void *, unsigned n) {', '''
std::vector<uint8_t> monitor;
std::vector<uint8_t> disk;
unsigned tud_audio_write(const void *src, unsigned n) {
  auto p=static_cast<const uint8_t*>(src);
  monitor.insert(monitor.end(),p,p+n);''')
src = src.replace('memset(b, lba, 512);','''
  if(lba>=disk.size()/512) return false;
  memcpy(b,disk.data()+512*lba,512);''')
Path('fake.hpp').write_text(src.replace('Status', 'FakeStatus'))
Path('rp.cpp').write_bytes((io/'rp.cpp').read_bytes())
