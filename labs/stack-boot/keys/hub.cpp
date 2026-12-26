#include "sim.hpp"
#include "console.hpp"
#include <auto.hpp>
#include <fstream>
using namespace crossing;
static Engine p;
static Rig r(p);
static Auto h;
static void tick(unsigned n) {
  while (n--) {
    r.poll();
    assert(r.render(48));
    iso.consumed = iso.produced;
  }
}
int main(int argc,char **argv) {
  std::ifstream in("inputs/common/reference/Crossing.mmp", std::ios::binary);
  std::vector<Byte> song{std::istreambuf_iterator<char>(in), {}};
  sounds();
  assert(p.open(mm161::Source::bytes(song.data(), song.size())));
  assert(r.start() && r.io.enable(Host) == Code::Ok);
  assert(!r.io.connected && !p.enabled);
  for (int i = 0; i < 165; i++)
    h.step(r);
  assert(h.phase == NoPanel);
  for (unsigned i = 4; i <= 7; i++) {
    int count = 0;
    unsigned prev = 0;
    for (int t = 0; t < 2400; t += 10) {
      auto v = light(Phase(i), t);
      count += v && !prev;
      prev = v;
    }
    assert(count == int(i) - 2);
  }
  if(argc==1)sim::mount(1, 1, 2);
  sim::mount(2, 2, 4);
  sim::mount(3, 3, 3);
  sim::mount(4, 4, 0);
  for (int i = 0; i < 10; i++)
    h.step(r);
  assert(r.io.drive.pending);
  R163MockStatus ok;
  tuh_msc_complete_data_t done{&ok, fake::token};
  diskDone(3, &done);
  assert(stick::select(r));
  extern int format();
  assert(format()==0);
  static FATFS fs;
  static FIL file;
  assert(f_mount(&fs,"",1)==FR_OK && f_open(&file,"CROSS15.BIN",FA_CREATE_NEW|FA_WRITE)==FR_OK);
  std::ifstream pack("/mnt/data/Crossing-1.5/R179/CROSS15.BIN",std::ios::binary);
  char chunk[8192]; UINT n;
  while(pack.read(chunk,sizeof chunk))assert(f_write(&file,chunk,sizeof chunk,&n)==FR_OK && n==sizeof chunk);
  assert(f_close(&file)==FR_OK);
  h.step(r);
  for(unsigned i=0;i<55;i++)h.step(r);
  assert(stick::loaded);
  if(argc==2 && !strcmp(argv[1],"bank")){
    Console c(r);
    for(int id=1;id<=144;id++){
      char line[48];
      snprintf(line,sizeof line,id<=136?"gm 1 %d":"pocket 1 %d",id<=136?id:id-136);
      assert(!strcmp(c.command(line),"OK"));
      int key=id>=129 && id<=136 ? 36 : 60;
      r.peak=0;
      assert(p.play(1,144,key,105));
      for(unsigned j=0;j<450 && !r.peak;j++)tick(1);
      assert(!crossing::fault && r.peak);
      assert(p.play(1,128,key,0));
      p.panic();assert(p.resume());p.enabled=true;
    }
    puts("Board profile opened 128 GM presets, 8 GM kits and 8 Pocket instruments through console and FAT image. All rendered nonzero PCM.");
    return 0;
  }
  if(argc>1){
    unsigned ch=atoi(argv[1])-1;
    assert(h.phase==Ready && iso.mode);
    tick(4);assert(!r.peak);
    Byte note=ch==9?36:60;
    fake::rx[1]={{9,Byte(144+ch),note,100}};tick(80);
    fake::rx[1]={{8,Byte(128+ch),note,0}};tick(1);
    printf("No APC + CROSS15 + MIDI %u peak %u refused %u\n",ch+1,r.peak,r.refused);
    return !r.peak || r.refused || p.graph.held();
  }
  assert(h.phase == Phase::Ready && iso.mode && r.paint(0));
  auto u = r.io.devices.hub.usage();
  printf("native host alone, LED no APC and errors passed. %u nodes %u pipes "
         "%u B scratch %u ns periodic\n",
         u.nodes, u.pipes, u.reserved, u.ns);
  tick(4);
  assert(!r.peak);
  fake::rx[0] = {{9, 144, 63, 101}};
  fake::rx[1] = {{9, 144, 72, 93}};
  tick(12);
  assert(r.peak && fake::packets == 16);
  assert(r.paint(0));
  tud_mount_cb();
  fake::rx[4] = {{9, 144, 64, 100}};
  tick(24);
  assert(r.paint(1));
  fake::rx[0] = {{25, 144, 93, 127}};
  tick(1);
  h.step(r);
  assert(p.graph.muted() && !iso.mode);
  tick(2);
  h.step(r);
  assert(h.phase == Paused);
  for (int i = 0; i < 2; i++) {
    fake::rx[0] = {{25, 144, 91, 127}};
    tick(1);
    h.step(r);
    assert(h.phase == Phase::Read);
    h.step(r);
    assert(h.phase == Paused);
  }
  assert(stick::medium.generation==2);
  static mm179::Medium restart;
  assert(restart.mount(stick::medium.io) && restart.generation==2);
  static Engine recovered;
  assert(recovered.open(restart.current()) && recovered.project.version()==4 && !recovered.song.transport().playing);
  std::ifstream android("/mnt/data/Crossing-1.5/R178/Android.mmp",std::ios::binary);
  std::vector<Byte> image{std::istreambuf_iterator<char>(android),{}};
  static Engine imported;
  assert(imported.open(mm161::Source::bytes(image.data(),image.size())) && !imported.song.transport().playing);
  printf("Fresh mount recovered version 4, Android export opened stopped\n");
  printf("Two R179 commits passed\n");
  for(int key=48;key<=53;key++){
    fake::rx[0]={{9,144,(Byte)key,100}}; tick(1); h.step(r); h.step(r);
    assert(h.phase==Paused && stick::usable && !p.song.transport().playing);
  }
  assert(p.project.version()>1);
  printf("APC five songs and latest generation %u stopped\n",unsigned(p.project.version()));
  fake::rx[0] = {{25, 144, 93, 127}};
  tick(1);
  h.step(r);
  assert(!p.graph.muted());
  tuh_umount_cb(4);
  h.step(r);
  assert(h.phase == NoAudio);
  sim::mount(4, 4, 0);
  r.poll();
  h.step(r);
  assert(h.phase == Phase::Ready);
  tuh_umount_cb(1);
  h.step(r);
  assert(h.phase == Ready);
  r.peak=0;
  fake::rx[1]={{9,153,36,100}};tick(16);
  assert(r.peak && r.blink);
  printf("Keyboard drum after APC detach peak %u\n",r.peak);
  tuh_umount_cb(3);
  h.step(r);
  assert(h.phase==Fault && p.graph.muted());
  printf("host APC + simulated piano + MSC read + audio, PIO MIDI, %u lamp "
         "packets, %u stereo packets, peak %u, media loss muted, Panic, "
         "resume, reconnect passed\n",
         r.paints, fake::packets, r.peak);
}

extern "C" FRESULT f_mkfs(const TCHAR *, const MKFS_PARM *, void *, UINT);
int format() {
  unsigned char tmp[4096];
  MKFS_PARM parm{FM_FAT | FM_SFD, 1, 1, 64, 4096};
  return f_mkfs("", &parm, tmp, sizeof tmp);
}
