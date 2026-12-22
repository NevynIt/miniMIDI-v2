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

src=(common/'reference/replay.cpp').read_text()
src=src.replace(', pages[2][100][2048]', '')
a=src.index('bool read(void')
b=src.index('bool signal(',a)
src=src[:a]+'''
alignas(pizero::Rig) Byte adapter[sizeof(pizero::Rig)];
pizero::Rig *board;
pizero::Media storage{};
Player &fresh() {
  if(current) {
    if(board->io.connected) r163::tud_umount_cb();
    r163::owner=nullptr; // A simulated reset clears static RP driver ownership.
    board->~Rig();
    current->~Player();
  }
  current=new(workspace) Player({nullptr,observe,nullptr,pizero::Media::store()});
  board=new(adapter) pizero::Rig(*current);
  // The R164 fixture attaches all six inputs itself and checks their absence
  // before Connect. Use native USB for audio only in this test.
  board->io.ids.music=board->io.ids.panel=0;
  assert(board->start());
  r163::tud_mount_cb();
  tusb_control_request_t alt{};
  alt.wIndex=2;alt.wValue=1;
  r163::tud_audio_set_itf_cb(0,&alt);
  board->io.sendPCM=true;
  monitor.clear();
  return *current;
}
bool deliver(short *d,unsigned n){
  while(n){
    auto part=std::min(n,48u);
    board->io.poll(current->frame());
    if(!board->render(part)) return false;
    memcpy(d,board->block,4*part);
    n-=part;
    d+=2*part;
  }
  return !board->errors;
}
bool endpoint(unsigned offset,unsigned n){
  unsigned sent=monitor.size();
  unsigned left=r163::pc.used*4;
  return sent+left==n*4 && !memcmp(monitor.data(),pcm+2*offset,sent)
    && !memcmp(r163::pc.samples,reinterpret_cast<Byte*>(pcm+2*offset)+sent,left);
}
''' +src[b:]
src=src.replace('p.render(pcm','deliver(pcm').replace('q.render(pcm','deliver(pcm')
src=src.replace('used = p.save(mm161::Sink::bytes(saved, cap), 3);','''
      TEST(endpoint(0,frames));
      used=storage.save(p,1);
      if(used) memcpy(saved,storage.source(1).memory,used);''')
src=src.replace('TEST(peak && peak < 32767);','TEST(endpoint(frames,96000)); TEST(peak && peak < 32767);')
src=src.replace('q.open(mm161::Source::bytes(saved, used))','q.open(storage.source(1))')
src=src.replace('int main(int argc, char **argv) {','''int main(int argc, char **argv) {
  memset(pizero::scratch,255,pizero::total);''')
Path('suite.cpp').write_text('#include "rp.cpp"\n#include "media.hpp"\n#include "rig.hpp"\n'+src)
