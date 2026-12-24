#include "sim.hpp"
#include <auto.hpp>
#include "console.hpp"
#include <fstream>
using namespace crossing;
static Engine p;
static Rig r(p);
static Auto h;
int main(){
 std::ifstream in("inputs/common/reference/Crossing.mmp",std::ios::binary);
 std::vector<Byte> song{std::istreambuf_iterator<char>(in),{}};
 assert(p.open(mm161::Source::bytes(song.data(),song.size())));
 sounds();
 assert(r.start() && r.io.enable(Host)==Code::Ok);
 sim::mount(1,1,2);sim::mount(2,2,4);sim::mount(3,3,0);
 tud_mount_cb();
 for(int i=0;i<60;i++)h.step(r);
 assert(h.phase==Ready);
 Console c(r);
 for(auto pkt:{fake::Packet{9,153,36,95},fake::Packet{8,137,36,0},fake::Packet{11,176,7,90},fake::Packet{15,248,0,0},fake::Packet{4,240,1,2},fake::Packet{5,247,0,0}}){
   auto a=fake::tx[2-1].size(),b=fake::tx[4].size();
   fake::rx[4].push_back(pkt); fake::rx[1].push_back(pkt);
   r.poll();r.poll();
   assert(fake::tx[1].size()==a+1 && fake::tx[1].back()==pkt);
   assert(fake::tx[4].size()==b+1 && fake::tx[4].back()==pkt);
 }
 fake::Packet panel{25,144,82,1};
 fake::rx[4].push_back(panel);r.poll();assert(fake::tx[0].back()==panel);
 puts(c.command("bridge"));
 c.command("bridge off");
 fake::rx[4].push_back(panel);fake::rx[1].push_back(panel);r.poll();
 assert(r.io.toHub==7 && r.io.toComputer==6);
 c.command("bridge on");
 tuh_umount_cb(2);r.poll();
 fake::Packet off{8,128,60,0};
 fake::rx[4].push_back(off);r.poll();
 assert(fake::tx[0].back()==off && fake::tx[1].size()==6);
 puts("USB MIDI both directions, notes, CC, clock, SysEx fragments, APC panel, disable and detach passed");
}
