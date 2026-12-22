// Read-only FatFs disk for a separately installed prefix of a disposable
// R91 volume. Never write sectors. The unused suffix is logically zero.
#include "reader.hpp"
#include "diskio.h"
namespace {
const uint8_t* image;
unsigned prefix;
FATFS fs;
}
extern "C" DSTATUS disk_status(BYTE d){return d || !image ? STA_NOINIT : 0;}
extern "C" DSTATUS disk_initialize(BYTE d){return disk_status(d);}
extern "C" DRESULT disk_ioctl(BYTE d,BYTE cmd,void*) {
    return !disk_status(d) && cmd==CTRL_SYNC ? RES_OK : RES_ERROR;
}
extern "C" DRESULT disk_write(BYTE,const BYTE*,LBA_t,UINT){return RES_WRPRT;}
extern "C" DRESULT disk_read(BYTE d,BYTE* dst,LBA_t lba,UINT count) {
    if(disk_status(d) || !count || lba>=16384 || count>16384-lba) return RES_ERROR;
    const unsigned start=lba*512, n=count*512;
    const unsigned present=start>=prefix ? 0 : prefix-start<n ? prefix-start : n;
    if(present) std::memcpy(dst,image+start,present);
    if(present<n) std::memset(dst+present,0,n-present);
    return RES_OK;
}
extern "C" bool atlas_mount(const uint8_t* base,unsigned bytes) {
    r65::detach();
    f_mount(nullptr,"",0);
    image=nullptr;
    if(!base || bytes<65*512 || bytes>8*1024*1024 || bytes%512 ||
       std::memcmp(base+43,"R65 PRIVATE",11) ||
       std::memcmp(base+512,base+33*512,32*512)) return false;
    image=base; prefix=bytes;
    if(f_mount(&fs,"",1)!=FR_OK || r65::attach(1,false,false)!=r65::Result::Ok) {
        image=nullptr;
        return false;
    }
    return true;
}
