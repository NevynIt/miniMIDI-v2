#include <initializer_list>
#include "mini/sequencer.hpp"
#include <cassert>
#include <cstdio>
extern "C" int replay(unsigned,unsigned,unsigned);
extern "C" int field(unsigned,unsigned);
static void compare(void *ctx,const mini::Output &o) {
  int i=(*static_cast<int *>(ctx))++;
  assert(field(i,0)==int(o.frame) && field(i,1)==o.midi.status);
  assert(field(i,2)==o.midi.a && field(i,3)==o.midi.b);
}
int main() {
  for(unsigned i=0;i<3;i++) {
    int index=0;
    const int n=replay(i,0,0);
    mini::Sequencer old({&index,compare});
    mini::Arp a;
    a.order=static_cast<mini::Order>(i);
    a.gate=50;
    assert(old.arp(a));
    old.advance(5);
    for(auto m : {mini::Midi{144,67,80},mini::Midi{144,60,96},mini::Midi{144,64,88}})
      assert(old.input(mini::Input::Arp,m));
    old.advance(48000);
    for(unsigned char key : {67,60,64})
      assert(old.input(mini::Input::Arp,{128,key,0}));
    old.advance(48000);
    assert(n==16 && n==index && !old.transport().playing);
  }
  std::puts("PASS existing C++ Sequencer ascending, descending and bounce, 48 exact MIDI deliveries");
}
