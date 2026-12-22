// Alternate transport for a folder already installed and verified under R133.
// The caller owns the verified volume and its lifetime. No mount, writes,
// dynamic path from media, or second host. Works with FF_FS_READONLY.
#pragma once
#include "verified.hpp"
#include "ff.h"
namespace atlas {
class Folder {
    char base[24]="miniMIDI/NATIVE00/";
    unsigned lease=0;
    bool read(const char* name,unsigned size,unsigned start,void* dest,unsigned n) {
        char path[64];
        if(!lease || std::strlen(name)>32 || std::strstr(name,"..") || std::strchr(name,':') ||
           start>size || n>size-start) return false;
        std::strcpy(path,base);
        std::strcat(path,name);
        FIL file;
        if(f_open(&file,path,FA_READ)!=FR_OK) return false;
        UINT got=0;
        const bool ok=f_size(&file)==size && (!start || f_lseek(&file,start)==FR_OK) &&
                      f_read(&file,dest,n,&got)==FR_OK && got==n;
        return f_close(&file)==FR_OK && ok;
    }
  public:
    void bind(unsigned number,unsigned session) {
        if(!number || number>99){detach();return;}
        base[15]=char('0'+number/10);
        base[16]=char('0'+number%10);
        lease=session;
    }
    void detach(){lease=0;}
    bool mount() const {return lease!=0;}
    unsigned generation() const {return lease;}
    bool fetch(const char* name,void* dest,unsigned n){return read(name,n,0,dest,n);}
    bool index(unsigned id,Row& row){
        return id<Objects && read("ATLAS.IDX",Objects*sizeof(Row),id*sizeof(Row),&row,sizeof row);
    }
};
} // namespace atlas
