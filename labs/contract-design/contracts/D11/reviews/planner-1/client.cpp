#include "D11/v1/contract.hpp"
#include <cassert>
#include <cstdio>

using namespace minimidi::planning;
namespace pkg=minimidi::native;

int main() {
    constexpr pkg::Target target{1,2,3};
    const pkg::Module modules[]{{target,pkg::Binding::context,{},{}}};
    const Resource banks[]{{Kind::sram,2240},{Kind::external,256}};
    const Claim claims[]{{9,0,0,2048,64},{1,0,2048,64,64},
                          {2,0,2112,64,64},{3,0,2176,64,64},{3,1,0,256,64}};
    const Word a[]{0,1}, b[]{0,2}, c[]{0,3,4};
    Demand sink[]{{1,8,51,51}};
    const Budget cores[]{{48000000,600,300,50,50},{24000000,100,200,100,100}};
    Job jobs[]{{1,0,Path::block,600,a},{1,0,Path::turn,300,a},
               {2,1,Path::turn,200,b},{3,1,Path::turn,150,c}};
    Deadline due[]{{1,1,3,99},{2,0,0,96}};
    const Node node{target,48000,modules,banks,claims,sink,cores,jobs,due,{}};
    // Synthetic identity fixtures. No artifact or qualification is issued.
    const Build old{{1},41}, moved{{1},42};
    const Evidence proof{old,Grade::replay};
    auto r=assess(node,old,proof);
    assert(r.issue==Issue::none && r.grade==Grade::replay);
    sink[0].requested=52;
    r=assess(node,Build{{1},45},proof);
    assert(r.issue==Issue::workload && r.row==0 && r.other==8);
    sink[0].requested=51;
    jobs[3].core=0;
    due[0].leadFrames=130;
    r=assess(node,Build{{1},43},proof);
    assert(r.issue==Issue::lead && r.row==0 && r.other==1);
    due[0].leadFrames=131;
    assert(assess(node,moved,proof).issue==Issue::stale);
    assert(assess(node,moved,{moved,Grade::unsupported}).issue==Issue::unsupported);
    const Evidence fresh{moved,Grade::replay};
    r=assess(node,moved,fresh);
    assert(r.issue==Issue::none && r.grade==Grade::replay);
    jobs[0].memory=c;
    r=assess(node,Build{{1},44},fresh);
    assert(r.issue==Issue::memory && r.row==0 && r.other==4);
    jobs[0].memory=a;
    assert(assess(node,moved,fresh).issue==Issue::none);
    std::printf("lead=99/131 node=%zu job=%zu claim=%zu report=%zu\n",
                sizeof(Node),sizeof(Job),sizeof(Claim),sizeof(Report));
}
