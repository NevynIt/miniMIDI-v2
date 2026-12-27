#include "contract.hpp"
#include <cstdio>

using namespace minimidi;
using namespace minimidi::planning;

#define CHECK(test) do { if (!(test)) return __LINE__; } while (false)

int main() {
    constexpr native::Target target{7,2,1};
    const native::Module modules[]={{target,native::Binding::direct,{},{}},
                                    {target,native::Binding::context,{},{}}};
    const Resource banks[]={{Kind::sram,4096},{Kind::external,2048}};
    const Claim claims[]={{1,0,0,2048,2048},{2,0,2048,2048,2048},{3,1,0,64,64}};
    const Word local[]={0}, remote[]={1,2};
    const Budget cores[]={{120000000,60000,10000,5000,5000},
                          {120000000,0,70000,5000,5000}};
    Job jobs[]={{1,0,Path::block,60000,local},{1,0,Path::turn,10000,local},
                {2,1,Path::turn,60000,remote},{3,1,Path::turn,70000,remote}};
    Deadline due[]={{1,2,5,133},{3,0,7,103}};
    const Node node{target,48000,modules,banks,claims,{},cores,jobs,due,{}};
    // Synthetic profile IDs for immutable snapshots within each assessment.
    auto check=[&](Word id, Grade grade=Grade::replay) {
        const Build build{{9},id};
        return assess(node,build,{build,grade});
    };
    CHECK(check(1).grade==Grade::replay);
    --due[1].leadFrames;
    const auto shortfall=check(2);
    CHECK(shortfall.issue==Issue::lead && shortfall.row==1 && shortfall.other==3);
    ++due[1].leadFrames;
    due[0].deferrals=UINT32_MAX;
    CHECK(check(3).issue==Issue::lead);
    due[0].deferrals=2;
    jobs[0].memory=remote;
    CHECK(check(4).issue==Issue::memory && check(4).other==2);
    jobs[0].memory=local;
    ++jobs[3].inclusive;
    CHECK(check(5).issue==Issue::turn);
    --jobs[3].inclusive;
    CHECK(check(1,Grade::unsupported).issue==Issue::unsupported);
    CHECK(check(1).issue==Issue::none && check(1).grade==Grade::replay);
    std::printf("lead row=%u job=%u replay restored; Node=%zu Job=%zu Deadline=%zu\n",
                unsigned(shortfall.row),unsigned(shortfall.other),
                sizeof(Node),sizeof(Job),sizeof(Deadline));
}
