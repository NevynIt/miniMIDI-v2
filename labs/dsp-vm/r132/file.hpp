#pragma once
#include <cassert>
#include <cstdio>
#include <unistd.h>
extern "C" bool media(int fd);
const char *mountDisk(bool restart,bool inserted);
extern unsigned writes;
// Only R91's private unlinked descriptor is handed to FatFs. The packed
// flash image omits zero sectors past the last file, restored here by ftruncate.
inline FILE* disposable(const char* path) {
    auto* volume=std::tmpfile();
    auto* from=std::fopen(path,"rb");
    assert(from && volume);
    uint8_t buf[4096];
    while(auto n=fread(buf,1,sizeof buf,from)) assert(fwrite(buf,1,n,volume)==n);
    assert(!ferror(from) && !fclose(from) && ftell(volume)<=8*1024*1024 && !fflush(volume));
    assert(!ftruncate(fileno(volume),8<<20) && media(fileno(volume)));
    mountDisk(false,true);
    return volume;
}
