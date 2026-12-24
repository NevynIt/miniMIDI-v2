#include "banks.hpp"
#include <cassert>
#include <cstdio>
using namespace mm164;
struct File {
 FILE *file;
 unsigned size;
 unsigned largest=0, reads=0;
 bool fail=false;
 File(const char *name,const char *mode="rb"):file(fopen(name,mode)){
   assert(file);fseek(file,0,SEEK_END);size=ftell(file);
 }
 ~File(){fclose(file);}
 static bool get(void *ctx,unsigned pos,unsigned n,Byte *dst){
   auto &f=*(File*)ctx;
   f.largest=std::max(f.largest,n);f.reads++;
   return !f.fail && !fseek(f.file,pos,SEEK_SET)&&fread(dst,1,n,f.file)==n;
 }
 crossing::Media media(){return {this,size,get};}
 mm161::Source source(){return {this,size,1,[](void*){return 1u;},
   [](void *ctx,unsigned pos,Byte *dst,unsigned n){return get(ctx,pos,n,dst);}};}
};
struct Takes{
 FILE *f=tmpfile();
 bool fail=false;
 unsigned writes=0;
 static bool seek(FILE *f,unsigned id,unsigned page){
   return f&&id>=1&&id<=3&&page<100&&!fseek(f,((id-1)*100+page)*2048,SEEK_SET);
 }
 mm160::Store store(){
  return {this,100,
    [](void *ctx,unsigned id,unsigned k,Byte *dst){
      auto &d=*(Takes*)ctx;return seek(d.f,id,k)&&fread(dst,1,2048,d.f)==2048;},
    [](void *ctx,unsigned id,unsigned k,const Byte *src){
      auto &d=*(Takes*)ctx;d.writes++;return !d.fail&&seek(d.f,id,k)&&fwrite(src,1,2048,d.f)==2048;},
    [](void *ctx,unsigned){return fflush(((Takes*)ctx)->f)==0;}};
 }
 ~Takes(){if(f)fclose(f);}
};
int main(){
 File gm("pack/GM/TimGM6mb.sf2"),kit("pack/Pocket.pcm"),song("pack/Crossing.mmp");
 static Takes disk;
 static Player p({nullptr,nullptr,nullptr,disk.store()});
 assert(p.open(song.source()));
 auto patch=mm159::instrument(0);
 memcpy(patch.voice.literal[0],"TGM",3);
 patch.voice.literal[0][3]=40;
 assert(p.activate(1,&patch)==Status::unavailable);
 assert(crossing::install(true,gm.media())&&crossing::install(false,kit.media()));
 p.enabled=true;
 assert(p.activate(1,&patch)==Status::ok);
 short b[960];
 assert(p.play(1,144,60,101));
 assert(p.render(b,480)&&gm.reads&&gm.largest==2);
 gm.fail=true;
 p.render(b,480);assert(crossing::fault);gm.fail=crossing::fault=false;
 p.panic();assert(p.resume());
 assert(p.program(1,Sound::Tines)==Status::ok);
 for(int i=0;i<12;i++)assert(p.rack.send({p.frame(),1,144,Byte(48+i),100})==Status::ok);
 assert(p.rack.send({p.frame(),1,144,60,100})==Status::voices);
 assert(p.rack.demand().voices==12);
 p.panic();assert(p.resume());
 puts("Voice 13 refused, previous 12 retained, Panic resumed");
 assert(p.tape.record(1,48000)==mm160::Status::ok);
 for(unsigned lap=1;lap<=2;lap++){
   if(lap==2)assert(p.tape.overdub(2)==mm160::Status::ok);
   assert(p.play(1,144,60+lap,100));
   for(int i=0;i<100;i++){if(i==40)p.play(1,128,60+lap,0);assert(p.render(b,480));}
   assert(p.tape.take()==lap);
 }
 disk.fail=true;
 assert(p.tape.overdub(3)==mm160::Status::ok);
 for(int i=0;i<5;i++)p.render(b,480);
 assert(p.tape.fault()!=mm160::Status::ok&&p.tape.take()==2);
 printf("Player %zu bytes, project max request %u, GM max request %u, %u tape writes incl failure. Prior take retained.\n",sizeof p,song.largest,gm.largest,disk.writes);
}
