#include "vendor/r159/engine.hpp"
#include <cassert>
#include <cstdio>
int main(){
 using namespace mm159;
 auto u=stock(Sound::Cascade)->insert[1];
 Insert fast;State ref{};
 assert(fast.load(u)==Status::ok);
 uint32_t x=3;
 for(int i=0;i<200000;++i){
  x=1664525*x+1013904223;
  auto s=Sample(x>>16);
  unsigned knob=x&127;
  assert(fast.tick(s,knob)==detail::process(ref,u,s,knob));
 }
 puts("Stereo return matches generic VM exactly on 200000 changing samples and controls");
}
