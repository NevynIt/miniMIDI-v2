// Test only. The existing song engine remains outside the provider.
#include "mm160.hpp"
#include "transport.h"
#include <cassert>
#include <cstdio>

int main() {
  mini::Sequencer old;
  static_assert(mini::beat == P05_QUARTER);
  assert(old.tempo(125000));
  old.play();
  frame_source clock;
  assert(frame_start(&clock,73,0,48000));
  p05_state state;
  assert(!p05_init(&state,&clock.next));
  for (unsigned f=0; f<416672; f+=32) {
    frame_tick t;
    assert(frame_next(&clock,&t));
    p05_event in[3] = {{125000,0,P05_TEMPO},{0,0,P05_START}};
    unsigned n=f?0:2;
    for (unsigned k=0;k<32;k++) {
      const auto a=f+k;
      if ((a<359040 && a%960==0) || (a>=373440 && a<416640 && (a-373440)%1200==0))
        in[n++]={0,(uint8_t)k,P05_PULSE};
    }
    p05_view v;
    assert(!p05_block(&state,&t,in,n,&v));
    assert(mm160::position(old).frame == t.block.first);
    for (unsigned k=0;k<32;k++) {
      if (n && in[n-1].op == P05_PULSE && in[n-1].offset == k)
        assert(old.input(mini::Input::Clock,{248,0,0}));
      assert((uint64_t)old.transport().position == p05_position(&v,k).tick);
      old.advance(1);
      const auto prev=old.transport();
      assert((uint32_t)prev.milliBpm==v.at[k].speed && (int)prev.clock==v.at[k].sync);
    }
  }
  std::puts("PASS R160 frame snapshot and existing C++ clock: 416672 exact tick, tempo and sync frames");
}
