// Adapt R91's snapshot path and FatFs read to an already mounted volume.
// Only the disposable host builder and diagnostic sector adapters mount media.
#pragma once
#include "verified.hpp"
#include "restore.hpp"
#include "ff.h"
namespace atlas {
struct Reader {
    r65::Saved saved{};
    unsigned reads=0,bytes=0;
    bool mount() {
        saved={};
        return r65::inspect("ATLAS",saved) && saved.generation==1 &&
               saved.tone.extension[0]==91;
    }
    unsigned generation() const { return saved.generation; }
    void detach() {saved={};}
    bool fetch(const char* name,void* dest,unsigned size) {
        ++reads; bytes+=size;
        return saved.generation && restore::fetch(saved,name,dest,size);
    }
    bool index(unsigned id,Row& row) {
        ++reads; bytes+=sizeof row;
        char path[96];
        restore::path(path,saved,"ATLAS.IDX");
        FIL entry; UINT n=0;
        if(!saved.generation || id>=Objects || f_open(&entry,path,FA_READ)!=FR_OK) return false;
        const bool ok=f_size(&entry)==sizeof(Row)*Objects &&
                      f_lseek(&entry,id*sizeof(Row))==FR_OK &&
                      f_read(&entry,&row,sizeof row,&n)==FR_OK && n==sizeof row;
        return f_close(&entry)==FR_OK && ok;
    }
};
} // namespace atlas
