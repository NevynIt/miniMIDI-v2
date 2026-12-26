#include "banks.hpp"
static Bytes transfer, saved;
static short block[960];
static bool muted;
extern "C" {
Byte *buffer(unsigned n){transfer.resize(n);return transfer.data();}
static bool readMemory(void *ctx,unsigned pos,unsigned n,Byte *dst){
  memcpy(dst,(Byte*)ctx+pos,n);return true;
}
int install(int gm){
  static Bytes file[2];
  if(deck||unsigned(gm)>1)return 0;
  crossing::Media m{transfer.data(),unsigned(transfer.size()),readMemory};
  if(!crossing::install(gm,m))return 0;
  file[gm].swap(transfer);
  return 1;
}
int loadProject(){return swapProject(transfer);}
unsigned storeProject(){return deck?save(saved):0;}
Byte *projectData(){return saved.data();}
int cmd(int op,int a,int b,int c){
  if(!deck)return 0;
  info.clear();
  if(!action(op,a,b,c)){if(info.empty())error(deck->p.error);return 0;}
  return 1;
}
const char *message(){return info.c_str();}
void mute(int value){muted=value;}
short *render(){
  if(!deck)return nullptr;
  auto &d=*deck;
  if(d.dub && !d.p.tape.cursor()){
    d.dub=false;
    if(d.p.tape.active()&&d.p.tape.overdub(d.next())!=mm160::Status::ok)error("Overdub refused");
  }
  crossing::fault=false;
  if(!d.p.render(block,480))error(d.p.error);
  if(crossing::fault)error("External sample read failed");
  if(muted)memset(block,0,sizeof block);
  return block;
}
int drain(int *dst,int max){
  if(!deck||max<=0)return 0;
  auto &q=deck->queue;
  int n=std::min(max,int(q.size()));
  if(n)memcpy(dst,q.data(),4*n);
  q.erase(q.begin(),q.begin()+n);
  return n;
}
}
namespace crossing {
bool mount(mm161::Source src,mm160::Store pages){
  std::unique_ptr<Deck> next(new Deck(pages));
  if(!next->open(src)){error(next->p.error);return false;}
  if(deck)deck->p.panic();
  deck.swap(next);
  return true;
}
unsigned commit(mm161::Sink sink){
  return deck?deck->p.save(sink,deck->p.project.version()+1):0;
}
}
