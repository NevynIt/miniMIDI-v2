#include "sim.hpp"
#include <auto.hpp>
#include <fstream>
using namespace crossing;
static Engine p;
static Rig r(p);
static Auto h;
int main(int argc,char **argv){
 bool apc=argc==1;
 unsigned ch=apc?0:atoi(argv[1])-1;
 std::ifstream in("inputs/common/reference/Crossing.mmp",std::ios::binary);
 std::vector<Byte> song{std::istreambuf_iterator<char>(in),{}};
 assert(p.open(mm161::Source::bytes(song.data(),song.size())));
 sounds();
 assert(r.start() && r.io.enable(Host)==Code::Ok);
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
 Byte note=ch==9?36:60;
 fake::rx[0]={{9,Byte(144+ch),note,96}};
 for(int i=0;i<100;i++)tick();
 fake::rx[0]={{8,Byte(128+ch),note,0}};
 tick();
 printf("%s channel %u peak %d refused %u enabled %x held %u\n",apc?"APC":"MIDI",ch+1,peak,r.refused,p.graph.patch().enabled,p.graph.held());
 return !peak || !r.blink || p.graph.held();
}
