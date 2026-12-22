#pragma once
#include "pool.hpp"
#include "pins.hpp"
#include <cstring>
#include "mbedtls/sha256.h"

namespace atlas {
constexpr unsigned Voices=8, Programs=128, Objects=Programs+2, Table=0, Shape=1;
static_assert(r35::Pages==64 && r35::Page==1024);
enum class Status : unsigned {Ok,Missing,Target,Abi,Integrity,Format,NoRoom,Busy,Cancelled,Muted,Absent};
struct Row {
    char magic[4];
    uint16_t target,abi,bytes,length;
    uint8_t id,entry,fixes,needs;
    char name[16];
    uint8_t digest[32];
};
static_assert(sizeof(Row)==64 && sizeof(lock)/32==Objects);
inline bool same(const void* data,unsigned size,const uint8_t* expected) {
    uint8_t digest[32];
    return mbedtls_sha256_ret(static_cast<const uint8_t*>(data),size,digest,0)==0 &&
           !std::memcmp(digest,expected,32);
}
// Serialize all reads and activation on the setup owner. Signed-off rows
// bind the target, ABI, dependencies, relocations and exact payload digest.
struct Stage {
    Row row{};
    alignas(4) uint8_t bytes[1024]{};
    unsigned serial=0;
    template<class Media> Status open(Media& media) {
        serial=0;
        if(!media.mount() || !media.fetch("manifest.json",bytes,manifestSize)) return Status::Absent;
        if(!same(bytes,manifestSize,folderHash)) return Status::Integrity;
        serial=media.generation();
        return serial?Status::Ok:Status::Absent;
    }
    template<class Media> Status inspect(Media& media,unsigned id) {
        if(id>=Objects) return Status::Format;
        if(!serial || serial!=media.generation() || !media.index(id,row)) return Status::Missing;
        if(row.target!=0x2350) return Status::Target;
        if(row.abi!=0x3502) return Status::Abi;
        if(!same(&row,sizeof row,lock[id])) return Status::Integrity;
        if(std::memcmp(row.magic,"NA01",4) || row.id!=id || !row.bytes || (row.bytes&3) ||
           row.length>sizeof bytes || row.length!=row.bytes+row.fixes*sizeof(r35::Fix) ||
           row.entry!=(id!=Table) || row.needs!=(id>Shape?3:0) || row.fixes!=(id>Shape?2:0) ||
           row.name[15]) return Status::Format;
        return Status::Ok;
    }
    template<class Media> Status get(Media& media,unsigned id) {
        auto result=inspect(media,id);
        if(result!=Status::Ok) return result;
        char path[]="Modules/M000.ARM";
        path[9]=char('0'+id/100);
        path[10]=char('0'+id/10%10);
        path[11]=char('0'+id%10);
        if(!media.fetch(path,bytes,row.length) || media.generation()!=serial) return Status::Missing;
        if(!same(bytes,row.length,row.digest)) return Status::Integrity;
        unsigned found=0;
        for(unsigned j=0;j<row.fixes;j++){
            auto f=fix(j);
            if(f.target>1 || f.add!=f.target || (f.at&3) || f.at+4>row.bytes ||
               bytes[f.at] || bytes[f.at+1] || bytes[f.at+2] || bytes[f.at+3]) return Status::Format;
            found|=1u<<f.target;
        }
        return found==row.needs ? Status::Ok : Status::Format;
    }
    r35::Fix fix(unsigned j) const {
        r35::Fix f{};
        std::memcpy(&f,bytes+row.bytes+sizeof(f)*j,sizeof f);
        return f;
    }
};
static_assert(sizeof(Stage)==1092);
} // namespace atlas
