// Cold selection only. Reuse one slot for all the native variants.
#include "starter.hpp"
namespace starter {
union Storage {
    Keys<Shared> shared;
    Keys<Compact> compact;
    Keys<Next> next;
    Storage() : shared{} {}
};
static Storage storage;
static_assert(sizeof(storage)==524);
void prepare(unsigned bank) {
    switch(bank){
    case 2: std::construct_at(&storage.shared); break;
    case 3: std::construct_at(&storage.compact); break;
    case 4: std::construct_at(&storage.next); break;
    }
}
unsigned runKeys(unsigned bank,int *mix,const Event *events,unsigned count) {
    auto call=[&](auto &s){s.render({mix,64},{events,count});return s.active();};
    switch(bank){
    case 2: return call(storage.shared);
    case 3: return call(storage.compact);
    default: return call(storage.next);
    }
}
}
