// The listener accepts only one raw stereo return per trial. No score,
// source code for the instruments, omission index or trial number.
#include "listen.hpp"
#include <cstdio>
int main(){
    static int16_t pcm[192000];
    if(fread(pcm,sizeof pcm,1,stdin)!=1 || fgetc(stdin)!=EOF) return 1;
    const auto m=demo::passive(pcm,r120::Role::C);
    const auto answer=demo::deliver(m);
    if(!m.complete() || answer.count!=2) return 2;
    printf("%d\n",demo::primary(answer));
}
