#pragma once
#include <cstdint>
#include <cstring>
namespace crossing {
struct Media {
  void *ctx;
  unsigned size;
  bool (*read)(void *,unsigned offset,unsigned bytes,unsigned char *dst);
  bool get(unsigned pos,unsigned n,void *dst) const {
    return read && pos<=size && n<=size-pos && read(ctx,pos,n,(unsigned char*)dst);
  }
};
inline bool fault=false;
struct PCM {
  Media media{};
  unsigned offset{},count{};
  bool empty() const{return !count;}
  unsigned size() const{return count;}
  short operator[](unsigned i) const {
    short sample=0;
    if(i>=count || !media.get(offset+2*i,2,&sample)){fault=true;return 0;}
    return sample;
  }
};
}
