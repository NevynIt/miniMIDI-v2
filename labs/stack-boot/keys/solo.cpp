#include "sim.hpp"
#include <auto.hpp>
#include <fstream>
using namespace crossing;
static Engine p;
static Rig r(p);
static Auto h;
static auto &rig=r;static auto &head=h;
static const char* action(const char*){return "state";}
#define TEST_SHELL
#include "phone.hpp"
int main(int argc,char **argv){
 bool apc=argc==1;
 unsigned ch=apc?0:atoi(argv[1])-1;
 std::ifstream in("inputs/common/reference/Crossing.mmp",std::ios::binary);
 std::vector<Byte> song{std::istreambuf_iterator<char>(in),{}};
 assert(p.open(mm161::Source::bytes(song.data(),song.size())));
 sounds();
 assert(r.start() && r.io.enable(Host)==Code::Ok);
 if(getenv("SWAP"))assert(fake::dp==12 && fake::dma==7);
 sim::mount(1,1,apc?2:4);
 for(int i=0;i<160;i++)h.step(r);
 assert(h.phase==NoAudio);
 sim::mount(2,2,0);
 for(int i=0;i<10;i++)h.step(r);
 assert(h.phase==Ready && iso.mode);
 int peak=0;
 auto tick=[&](){
   r.poll();assert(r.render(48));iso.consumed=iso.produced;
   for(auto x:fake::last)peak=std::max(peak,abs(int(x)));
 };
 tick();assert(!peak);
 if(argc==3){
  phone::interactive("lua");phone::interactive("v=21");
  assert(!strcmp(phone::interactive("print(v*2)"),"42"));
  assert(strstr(phone::interactive("while true do end"),"limit"));
  assert(!strcmp(phone::interactive("=v+2"),"23"));
  phone::interactive("exit");assert(!phone::shell);
  puts("Persistent Lua globals, print, instruction limit recovery and exit passed");
  assert(!strcmp(phone::run("return 2+3"),"5"));
  assert(strstr(phone::run("while true do end"),"limit"));
  assert(!strcmp(phone::run("return note(1,60,55)"),"ok"));
  for(int j=0;j<20;j++){tick();} assert(peak);
  assert(!strcmp(phone::run("return note(1,60,0)"),"ok"));
  puts(phone::run("return scan()"));return 0;
 }
 Byte note=ch==9?36:60;
 fake::rx[0]={{Byte(apc?9:25),Byte(144+ch),note,96}};
 for(int i=0;i<100;i++)tick();
 fake::rx[0]={{Byte(apc?8:24),Byte(128+ch),note,0}};
 tick();
 printf("%s channel %u peak %d refused %u enabled %x held %u\n",apc?"APC":"MIDI",ch+1,peak,r.refused,p.graph.patch().enabled,p.graph.held());
 return !peak || !r.blink || p.graph.held();
}
