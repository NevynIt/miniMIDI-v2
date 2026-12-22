#include "reader.hpp"
#include <cassert>
#include <cstdio>
extern "C" bool atlas_mount(const uint8_t*,unsigned);
static uint8_t bytes[512*1024];
int main() {
    auto* f=std::fopen("ATLAS.FAT","rb");
    assert(f);
    unsigned n=fread(bytes,1,sizeof bytes,f);
    assert(feof(f) && !fclose(f));
    atlas::Stage stage;
    atlas::Reader r;
    assert(atlas_mount(bytes,n) && stage.open(r)==atlas::Status::Ok);
    for(unsigned id=0;id<atlas::Objects;id++) assert(stage.get(r,id)==atlas::Status::Ok);
    bytes[512]^=1;
    assert(!atlas_mount(bytes,n));
    puts("Read-only Alpha reader · 130 verified objects · divergent FAT refused");
}
