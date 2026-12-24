#include "sim.hpp"
#include <auto.hpp>
#include "console.hpp"
#include <fstream>
using namespace crossing;
static Engine p;
static Rig r(p);
static Auto h;
static Console console184(r);
static void tick(){
  r.poll();assert(r.render(48));iso.consumed=iso.produced;
}
int main(){
 std::ifstream in("inputs/common/reference/Crossing.mmp",std::ios::binary);
 std::vector<Byte> song{std::istreambuf_iterator<char>(in),{}};
 assert(p.open(mm161::Source::bytes(song.data(),song.size())));
 sounds();
 assert(r.start() && r.io.enable(Host)==Code::Ok);
 tud_mount_cb();
 tusb_control_request_t req{};
 req.wIndex=2;req.wValue=1;
 assert(r163::tud_audio_set_itf_cb(0,&req));
 for(int i=0;i<60;i++)h.step(r);
 assert(p.enabled);
 tick();assert(fake::pcBytes==192);
 for(auto x:pcRecord)assert(x==0);
 fake::rx[4]={{9,153,36,95}};
 for(int i=0;i<10;i++)tick();
 assert(r.peak && !r.refused && !memcmp(pcRecord,r.block,192));
 fake::rx[4]={{8,137,36,0}};tick();
 sim::mount(1,1,4);sim::mount(2,2,0);
 for(int i=0;i<8;i++)h.step(r);
 assert(h.phase==Ready);
 req.wIndex=1;assert(r163::tud_audio_set_itf_cb(0,&req));
 console184.command("mirror on");
 fake::rx[0]={{9,144,63,90}};
 for(int i=0;i<25;i++){
   tick();
   for(int j=0;j<96;j++){
     assert(pcRecord[j]==r.block[j]);
     assert(fake::last[j]==pcRecord[j]+128);
   }
 }
 assert(!fake::tx[4].empty());
 console184.command("mute");tick();
 for(int j=0;j<96;j++)assert(!pcRecord[j] && !fake::last[j]);
 console184.command("enable");tick();
 assert(r.io.pcRead==27 && r.io.pcSent==39);
 puts(console184.command("audio"));
 req.wValue=0;
 assert(r163::tud_audio_set_itf_close_ep_cb(0,&req));
 req.wIndex=2;assert(r163::tud_audio_set_itf_close_ep_cb(0,&req));
 assert(!r.io.receivePCM && !r.io.sendPCM);
 puts("Native MIDI drums to stereo capture without hub, mirrored USB keyboard, simultaneous playback and synth, no loopback, mute and close passed");
}
