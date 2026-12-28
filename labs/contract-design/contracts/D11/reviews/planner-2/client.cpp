#include "D11/v2/contract.hpp"
#include <cassert>
#include <cstdio>

using namespace minimidi::planning;
namespace pkg=minimidi::native;

int main() {
    constexpr pkg::Target host{3,1,1};
    const pkg::Module modules[]{{host,pkg::Binding::context,{},{}}};
    const Resource bank[]{{Kind::sram,2240}};
    const Claim claims[]{{9,0,0,2048,64},{1,0,2048,64,64},
                          {2,0,2112,64,64},{3,0,2176,64,64}};
    const Word a[]{0,1}, b[]{0,2}, c[]{0,3};
    const Budget cores[]{{48000000,0,400,200,100},{24000000,0,250,100,100}};
    Job jobs[]{{1,0,Path::turn,400,a},{2,1,Path::turn,250,b},
               {3,0,Path::turn,200,c}};
    Deadline due[]{{0,0,5,101},{1,2,1,129}};
    const Node node{host,48000,modules,bank,claims,{},cores,jobs,due,{}};
    // Synthetic profiles for distinct snapshots sharing one image.
    const Build initial{{7},1}, revised{{7},3};
    const Evidence original{initial,Grade::replay};
    assert(assess(node,initial,original).grade==Grade::replay);
    jobs[2].core=1;
    auto r=assess(node,Build{{7},2},original);
    assert(r.issue==Issue::lead && r.row==1 && r.other==1);
    due[0].leadFrames=69;
    due[1].leadFrames=161;
    assert(assess(node,revised,original).issue==Issue::stale);
    const Evidence updated{revised,Grade::replay};
    assert(assess(node,revised,updated).grade==Grade::replay);
    jobs[2].core=0;
    r=assess(node,Build{{7},4},updated);
    assert(r.issue==Issue::lead && r.row==0 && r.other==0);
    due[0].leadFrames=101;
    due[1].leadFrames=129;
    r=assess(node,initial,original);
    assert(r.issue==Issue::none && r.grade==Grade::replay);
    std::printf("restored=replay jobs=%zu deadlines=%zu node=%zu\n",
                sizeof(jobs),sizeof(due),sizeof(node));
}
