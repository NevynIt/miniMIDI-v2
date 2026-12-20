#include "trial.hpp"
#include <cstdio>

struct Offline {
    void begin(){}
    void loaded(trial::Row &){}
    void rendered(trial::Row &){}
    void finished(){}
    unsigned read() { return 0; }
    void service(){}
};
int main(){
    Offline t;
    for(unsigned w : {32u,64u}) for(unsigned p=0;p<trial::End;p++) {
        unsigned n=p<ref::Paths?unsigned(ref::Count):p==trial::WideVM?16u:48u;
        for(unsigned j=0;j<n;j++){
            trial::Row r{};
            r.path=p;
            r.scene=p<ref::Paths?j:unsigned(ref::Count);
            r.notes=p<ref::Paths?0:j+1;
            r.width=w;
            trial::runOne(r,t);
            if(std::fwrite(&r,1,sizeof r,stdout)!=sizeof r) return 1;
        }
    }
}
