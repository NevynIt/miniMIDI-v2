#include "contract.hpp"
#include <cstdio>
using namespace minimidi;
using namespace minimidi::planning;

#define CHECK(x) do { if (!(x)) return __LINE__; } while (false)

int main() {
    const native::Target target{1,2,3};
    const native::Module modules[]={{target,native::Binding::context,{},{}}};
    const Resource banks[]={{Kind::sram,4096}};
    const Claim storage[]={{1,0,0,2048,2048},{1,0,2048,64,64},{2,0,2112,64,64}};
    const Word a[]={0,1}, b[]={0,2};
    const Budget cores[]={{96000000,40000,12000,8000,4000},
                          {96000000,40000,12000,8000,4000}};
    Job jobs[]={{1,0,Path::block,40000,a},{1,0,Path::turn,12000,a},
                {2,1,Path::turn,9000,b}};
    Deadline due[]={{1,0,0,96},{2,0,13,77}};
    const Node node{target,48000,modules,banks,storage,{},cores,jobs,due,{}};
    auto probe=[&](Word selection, Word proof) {
        return assess(node,Build{{1},selection},Evidence{{{1},proof},Grade::replay});
    };
    CHECK(probe(1,1).grade==Grade::replay);
    jobs[1].core=1;
    const auto split=probe(2,1);
    CHECK(split.issue==Issue::job && split.row==1 && split.other==0);
    jobs[0].core=1;
    const auto late=probe(3,1);
    CHECK(late.issue==Issue::lead && late.row==1 && late.other==2);
    due[1].leadFrames=108;
    CHECK(probe(4,1).issue==Issue::lead);
    due[1].leadFrames=109;
    CHECK(probe(5,1).issue==Issue::stale);
    const auto accepted=probe(5,5);
    CHECK(accepted.issue==Issue::none && accepted.grade==Grade::replay);
    CHECK(late.grade==Grade::unsupported && late.other==2);
    std::printf("split rejected, job 2 needs 109, stale rejected, replay restored\n");
    std::printf("Node %zu Job %zu Deadline %zu Report %zu\n",
                sizeof(Node),sizeof(Job),sizeof(Deadline),sizeof(Report));
}
