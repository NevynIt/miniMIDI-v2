#ifndef LLONG_MAX
#define LLONG_MAX __LONG_LONG_MAX__
#define LLONG_MIN (-LLONG_MAX-1LL)
#define ULLONG_MAX (2ULL*LLONG_MAX+1ULL)
#endif
extern "C" {
#include "lua.h"
#include "lauxlib.h"
}
#include <cstdio>
#include <cstdlib>

constexpr unsigned User=0x7000;
static unsigned note=60, peak, used;
static bool playing;
static char selected;
static char answer[120];

static void *allocator(void*,void *p,size_t old,size_t n) {
  if(!p) old=0;
  if(!n){free(p); used-=old; return nullptr;}
  if(n>32768 || used-old>32768-n) return nullptr;
  auto q=realloc(p,n);
  if(q){used=used-old+n; if(used>peak) peak=used;}
  return q;
}
static void limit(lua_State *l,lua_Debug*) {luaL_error(l,"instruction budget");}
static bool eq(lua_State *l,int i,const char *s){
  size_t n;
  auto a=luaL_checklstring(l,i,&n);
  return n==strlen(s)&&!memcmp(a,s,n);
}
static int update(lua_State *l){
  if(selected || lua_gettop(l)!=3 || !eq(l,1,"B")||!eq(l,2,"sampler"))
    return luaL_error(l,"target or image");
  selected=eq(l,3,"uart")?'U':eq(l,3,"i2c")?'I':eq(l,3,"tdm")?'T':0;
  if(!selected) return luaL_error(l,"transport");
  return 0;
}
static int edit(lua_State *l){
  auto v=luaL_checkinteger(l,1);
  if(v<0 || v>127) return luaL_error(l,"note");
  note=v;
  return 0;
}
static int loadSong(lua_State *l){
  if(!eq(l,1,"demo")) return luaL_error(l,"song");
  playing=false;
  note=64;
  return 0;
}
static int play(lua_State*){playing=true; return 0;}
static int stop(lua_State*){playing=false; return 0;}
static int save(lua_State*){strcpy(answer,"NO SD BACKEND");return 0;}
static int store(lua_State *l){
  auto v=luaL_checkinteger(l,1);
  static_assert(User==0x7000 && !(User%4096) && User+4096==0x8000);
  if(v<0 || v>127 || !full(User,255)) return luaL_error(l,"write refused");
  uint8_t page[FLASH_PAGE_SIZE];
  memset(page,v,sizeof page);
  auto irq=save_and_disable_interrupts();
  flash_range_program(User,page,sizeof page);
  restore_interrupts(irq);
  if(!full(User,v)) return luaL_error(l,"readback");
  strcpy(answer,"WROTE");
  return 0;
}
static void evaluate(const char *line){
  selected=0;
  strcpy(answer,"OK");
  lua_State *l=lua_newstate(allocator,nullptr);
  if(!l) return say("NO HEAP");
  lua_newtable(l);
  static const luaL_Reg api[]={{"update",update},{"edit",edit},{"load",loadSong},{"play",play},
    {"stop",stop},{"save",save},{"write",store},{nullptr,nullptr}};
  luaL_setfuncs(l,api,0);
  lua_setglobal(l,"mm");
  lua_sethook(l,limit,LUA_MASKCOUNT,4000);
  bool ok=!luaL_loadbufferx(l,line,strlen(line),"terminal","t")&&!lua_pcall(l,0,0,0);
  lua_close(l);
  if(!ok||used) return say("LUA ERROR");
  if(selected){
    mode=selected;
    approved=false;
    snprintf(answer,sizeof answer,"@B 50447350C057631C sampler %c %s",mode,HASH);
    say(answer);
    return request("BB");
  }
  say(answer);
}
static void terminal(const char *s){
  if(!strcmp(s,":id")) return request("ID");
  if(!strcmp(s,":state")){
    snprintf(answer,sizeof answer,"note %u play %u saved %u heap %u peak %u",note,unsigned(playing),at(User)[0],used,peak);
    return say(answer);
  }
  if(!strcmp(s,":restart")) restart();
  if(!strcmp(s,":B")) return request("BS");
  if(!strcmp(s,":C")) return request("CS");
  if(!strcmp(s,":reset")) {approved=false; return request("BR");}
  if(!strcmp(s,":mix48")) return request("BM");
  if(!strcmp(s,":mix60")) return request("BN");
  if(*s!=':') return evaluate(s);
  if(!mode) return say("NO REQUEST");
  if(!strncmp(s,":sector ",8)&&strlen(s)==11&&mode!='U'){
    char cmd[6]="BD";
    strcpy(cmd+2,s+8);
    return request(cmd);
  }
  if(!strcmp(s,":resume")) return request("BP");
  if(!strcmp(s,":verify")) {approved=false; return request("BH");}
  // These are native terminal lines. No activation API exists in Lua.
  for(char trial : "FG"){
    if(!trial) break;
    char expected[150];
    snprintf(expected,sizeof expected,":activate B 50447350C057631C sampler %c %c %s",mode,trial,HASH);
    if(!strcmp(s,expected)&&approved){
      approved=false;
      return request(trial=='F'?"BF":"BG");
    }
  }
  say("DENIED");
}
void controller(){
  char line[180];
  unsigned n=0;
  while(true){
    watchdog_update();
    if(!uart_is_readable(uart0)) continue;
    char c=uart_getc(uart0);
    if(c==29) {n=0; continue;}
    if(c=='\n'){
      if(n&&n<sizeof line){line[n]=0; terminal(line);}
      n=0;
    }else if(c<' '||c>'~') n=sizeof line;
    else if(n<sizeof line) line[n++]=c;
  }
}
