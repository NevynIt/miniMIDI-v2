#include "music.hpp"
#include <cstdio>
int main(){
    int omit;
    if(scanf("%d",&omit)!=1 || omit<0 || omit>=8) return 1;
    static int16_t voice[2*music::N],wet[2*music::N];
    music::bravo(voice,omit,true);
    music::charlie(voice,wet);
    return fwrite(wet,sizeof wet,1,stdout)==1?0:1;
}
