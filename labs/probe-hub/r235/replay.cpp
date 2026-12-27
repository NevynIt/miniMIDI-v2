#include "oled.hpp"
#include "pixel.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
int main(int argc,char**argv){
 static_assert(sizeof(r113::View)==200);
 assert(argc==2);
 uint8_t capture[364], pages[1024]={}, rows[1024]={}, wire[1024]={};
 for(auto &b:capture) assert(scanf("%2hhx",&b)==1);
 assert(capture[16]==8 && capture[357]==7 && capture[358]==128 && capture[360]);
 r113::View v{};
 if(atoi(argv[1])) v.mode=r113::Mode::Panic;
 else {v.bank=r113::Bank::Flash; v.scene=1; v.bpm=120; v.master=83;}
 assert(!memcmp(&v,capture+28,198));
 px_job job={{rows,1024,16,128,64,PX_MONO,0},1,0,0};
 for(int page=0;page<8;page++){
   auto row=pages+128*page;
   r113::draw::Row{row}.paint(v,page);
   for(int x=0;x<128;x++) for(int bit=0;bit<8;bit++)
     if(row[x]&(1<<bit)) rows[(8*page+bit)*16+x/8]|=128>>(x%8);
 }
 px_view target={wire,1024,128,128,64,PX_PAGE,0};
 px_sink sink;
 assert(px_init(&sink,PX_OLED,&target,255)==PX_OK);
 assert(px_submit(&sink,&job)==PX_OK);
 assert(px_service(&sink,257)==PX_INVALID);
 for(int i=1;i<=32;i++) assert(px_service(&sink,256)==(i==32?PX_DONE:PX_MORE));
 assert(!memcmp(wire,pages,1024) && !memcmp(wire+896,capture+228,128));
 for(auto b:wire) printf("%02x",b);
 puts("");
}
