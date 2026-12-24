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
 tud_mount_cb();
 sim::mount(1,1,0);sim::mount(2,2,2);
 auto node=&r.io.devices.hub.nodes[1];assert(node->epoch==r163::epoch[2]);
 node->count=1;assert(node->options[0].kind==Kind::MidiIn);
 Console c(r);
 for(int i=0;i<100;i++){r.poll();h.step(r);r.render(48);iso.consumed=iso.produced;r.paint(0,8);}
 puts(c.command("panel"));puts(c.command("patch"));puts(c.command("patch 1"));
 for(auto &pkt:fake::tx[1])assert(pkt[0]==0x19);
 assert(strstr(c.command("patch 1"),"Tines"));assert(!strcmp(c.command("patch 1 0 0"),"OK"));
 assert(strstr(c.command("lamps"),"green"));assert(fake::tx[1].back()[2]==7);
 unsigned master=p.set.song.master;fake::rx[1]={{0x1b,0xb0,55,127}};r.poll();assert(p.set.song.master<master);
 assert(r.lit && r.lampTx>=55);
 fake::rx[1]={{0x1b,0xb0,48,1},{0x19,144,0,127},{0x18,128,0,0}};
 r.poll();
 puts(c.command("panel"));assert(r.panelRx==4 && !r.refused);
 fake::rx[1]={{0x19,0x90,0x62,127},{0x18,0x80,0x62,0}};r.poll();
 assert(r.panelRx==6 && p.a.panel.page==live::MIDI);
 tuh_umount_cb(2);assert(!r.roles[2].generation && !r.io.apcPad());
 sim::mount(2,2,2);r.poll();assert(r.roles[2].generation && r.paint(0));
 puts("Keybed-only inventory: Shift, K8, lamps, detach and reattach passed");
}
