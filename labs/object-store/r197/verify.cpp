#include "runtime/mm161.hpp"
#include "runtime/file.hpp"
#include <cassert>
#include <cstdio>
int main(int argc,char** argv){
  using namespace mm161;
  File f;
  Project p;
  assert(argc==2 && f.open(argv[1]) && p.open(f.source())==Status::ok);
  assert(p.find("source.zip") && p.find("phrase.json"));
  if(!p.find("render.wav")) return 0;
  Stream s;
  assert(s.load(p,"render.wav")==Status::ok && s.note(60,127)==Status::ok);
  unsigned peak=0;
  while(s.active()){
    int16_t block[64];
    assert(s.service()==Status::ok);
    s.render(block,32);
    for(int x:block) if(unsigned(x<0?-x:x)>peak) peak=x<0?-x:x;
  }
  assert(peak && !s.underruns);
  printf("R161 render frames %u peak %u reads %u\n",s.frames(),peak,s.reads);
}
