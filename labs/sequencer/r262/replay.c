#include <stdio.h>
#include <assert.h>
int init(void),edit(unsigned),slice(void),render(void),field(unsigned,unsigned);
unsigned revision(void);
static void bar(unsigned i) {
  int n=render(),pad=-1;
  assert(n>=8);
  for(int j=0;j<n;j++)if(field(j,3)==2)pad=field(j,0);
  printf("%u,%u,%d,%d,%d,%d\n",i,revision(),field(0,4),(field(1,4)>>8)&127,n,pad);
}
int main(void) {
  puts("bar,revision,firstScene,firstPitch,events,padFrame");
  assert(!init());bar(1);
  assert(!edit(2) && slice()==5);bar(2);
  assert(slice()==5 && !slice());bar(3);
  const unsigned ops[]={0,3,1};
  for(unsigned i=0;i<3;i++) {
    assert(!edit(ops[i]) && slice()==5 && slice()==5 && !slice());
    bar(4+i);
  }
}
