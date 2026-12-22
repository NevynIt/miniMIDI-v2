// R91's original R65_EXTENDED commit reader + its exact path, fetch and
// validExtension functions. Disable the old session-copy operation.
#include "restore.hpp"
#include "ff.h"
#include <cstdio>
#include "store.cpp"
#include "snapshot.inc"
namespace r65 {
bool bundle(const Saved&,const Saved*,BaseTransfer){return false;}
}
namespace restore {
void invalidate(){r65::detach();}
extern "C" const char* mounted(uint32_t volume,bool,bool mirrors) {
    return mirrors && r65::attach(volume,false,false)==Result::Ok?"ready":"absent";
}
}
#ifdef R132_SEED
// Publish only to the host fixture adapter's private, unlinked disposable file.
bool commit_atlas() {
    r65::Saved saved{"ATLAS",1,{80,0,1,1,{91,1,0,0,0,0,1,9,7,10,91,0,1,2,0,0}}};
    uint8_t blank[512]{};
    return r65::write_file("Sets/ATLAS/A.OK",blank,512) && r65::publish(saved,false);
}
#endif
