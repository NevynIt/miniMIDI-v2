#include "control.hpp"
#include "medium.hpp"
#include <cassert>
#include <cstdio>
int main(int argc,char **argv){
  assert(argc==2);
  FILE *file=fopen(argv[1],"rb");assert(file);
  static mm179::Medium m;
  assert(m.mount({file,m.limit,1,[](void*){return 1u;},
    [](void *ctx,unsigned pos,uint8_t *dst,unsigned n){
      auto f=(FILE*)ctx;return !fseek(f,pos,SEEK_SET)&&fread(dst,1,n,f)==n;
    },nullptr,nullptr}));
  assert(crossing::install(true,{&m,m.sizes[0],m.readGM}));
  assert(crossing::install(false,{&m,m.sizes[1],m.readPocket}));
  for(int i=0;i<5;i++){
    assert(crossing::mount(m.song(i),m.store()));
    assert(cmd(0,1));
    for(int patch:{8,56,151}){
      assert(cmd(10,1,patch));
      int key=patch==151?36:60;
      assert(cmd(12,1,key,110));
      bool sound=false;
      for(int j=0;j<20;j++){
        auto b=render();assert(!crossing::fault);
        for(int k=0;k<960;k++)sound|=b[k]!=0;
      }
      assert(sound&&cmd(12,1,key,0)&&cmd(1)&&cmd(2));
    }
  }
  printf("R179 read-only pack, five projects, Pocket, GM violin, kit 8. Medium %zu bytes\n",sizeof m);
  assert(crossing::mount(m.song(0),m.store()));
  assert(cmd(0,1));
  for(int id=16;id<152;id++){
    int key=id<144?60:36;
    assert(cmd(10,1,id)&&cmd(12,1,key,110));
    bool audible=false;
    for(int j=0;j<45;j++){
      auto b=render();assert(!crossing::fault);
      for(int k=0;k<960;k++)audible|=b[k]!=0;
    }
    assert(audible&&cmd(1)&&cmd(2));
  }
  puts("All 136 external GM choices sounded in compact profile");
  fclose(file);
}
