#pragma once
#include "player.hpp"
namespace crossing {
// Validate the content digest against the pack manifest before mounting.
// Keep the backing file stable for the entire lifetime of the player.
inline bool install(bool gm,Media media){
  if(gm){
    if(media.size<mm159::sfOffset+mm159::sfBytes)return false;
    mm159::gmPcm={media,mm159::sfOffset,mm159::sfBytes/2};
    return true;
  }
  PCM next[72];
  unsigned pos=0;
  for(auto &clip:next){
    unsigned count;
    if(!media.get(pos,4,&count)||!count||count>(media.size-pos-4)/2)return false;
    clip={media,pos+4,count};
    pos+=4+2*count;
  }
  if(pos!=media.size)return false;
  memcpy(mm159::bank,next,sizeof next);
  return true;
}
}
