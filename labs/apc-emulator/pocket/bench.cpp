#define main linux_player_main
#include "app/session.hpp"
#undef main
#include <chrono>
#include <cstdio>
int main() {
    static Session s;
    int16_t block[384];
    unsigned char lights[248];
    for(int run=0;run<6;run++){
        unsigned total=0;
        auto start=std::chrono::steady_clock::now();
        s.event(-2);
        for(int i=0;i<4000;++i){
            total+=s.render(block,lights);
            s.info(lights+165);
            total+=lights[i%248];
        }
        auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start);
        printf("Native %u %.2f ms\n",total,elapsed.count());
    }
}
