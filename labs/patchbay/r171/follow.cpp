#include "hat.hpp"
#include <cassert>
#include <cstdio>
#include <vector>
using namespace hat;

int main(){
    std::vector<Action> edits;
    Surface panel(48000, [](void* p, Action e){
        static_cast<std::vector<Action>*>(p)->push_back(e);
        return true;
    }, &edits);
    State state{};
    state.lane=3;state.clip=2;
    Frame f=0;
    auto press=[&](Byte keys){
        assert(panel.sample(f,keys,state));
        f+=481;
        assert(panel.sample(f,keys,state));
    };
    auto tap=[&](Byte key){press(key);press(0);};
    press(0);
    tap(Down);tap(Down);
    for(auto view:{Steps,Overview}){
        state.running=true;
        state.step=3;
        press(Center);
        for(int step:{4,5,8,9,32,1,24,3}){
            state.step=step-1;
            auto s=panel.screen(state);
            assert(s.view==view && s.cursor==step-1 && s.channel==0 && s.held);
            assert(s.first==(view==Steps ? (step-1)/4*4:0));
            std::printf("%d/%d ",step,s.first+1);
        }
        press(0);
        assert(edits.size()==2 && edits.front().kind==EditBegin && edits.back().kind==EditEnd);
        for(auto e:edits)assert(e.a==3&&e.b==2&&e.c==3);
        edits.clear();
        state.running=false;
        for(int n=0;n<5;++n)tap(Right);
        assert(panel.screen(state).cursor==(view==Steps?5:10));
        std::puts("edit step 4, browse stopped OK");
        tap(Down);
    }
}
