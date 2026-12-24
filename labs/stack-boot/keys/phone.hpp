#pragma once
#include <cstdlib>
extern "C" {
#include "lua.h"
#include "lauxlib.h"
}
namespace phone {
static unsigned used;
static char reply[512];
static void *alloc(void *,void *ptr,size_t old,size_t size){
 if(!ptr)old=0;
 if(!size){free(ptr);used-=old;return nullptr;}
 if(size>16384-(used-old))return nullptr;
 void *p=realloc(ptr,size);
 if(p)used=used-old+size;
 return p;
}
static void limit(lua_State *l,lua_Debug*){luaL_error(l,"instruction limit");}
static int scan(lua_State *l){
 char buf[480];
 int n=snprintf(buf,sizeof buf,"phase=%d keys=%d apc=%d card=%d iso=%u rx=%u notes=%u last=%02x %02x %02x cable=%u refused=%u errors=%lu peak=%u",
 int(::head.phase),!!rig.roles[0].generation,!!rig.roles[1].generation,!!rig.io.devices.get(usbOut),unsigned(iso.mode),r163::rxCount,r163::noteCount,r163::lastMsg[1],r163::lastMsg[2],r163::lastMsg[3],r163::lastMsg[0]>>4,rig.refused,(unsigned long)rig.io.errors,rig.peak);
#if defined(NATIVE_PHONE) || defined(TEST_SHELL)
 n+=snprintf(buf+n,sizeof buf-n," tx=%u underruns=%u",iso.tx,iso.underruns);
#endif
 for(unsigned i=1;i<=CFG_TUH_DEVICE_MAX && n+55<int(sizeof buf);i++){
   auto &d=r163::seen[i];if(d.vid)n+=snprintf(buf+n,sizeof buf,"\r\nUSB%u %04x:%04x mounted=%d parse=%u",i,d.vid,d.pid,r163::mounted[i],d.rc);
 }
 if(l){lua_pushstring(l,buf);return 1;}
 snprintf(reply,sizeof reply,"%s",buf);return 0;
}
static int note(lua_State *l){
 int s=luaL_checkinteger(l,1),k=luaL_checkinteger(l,2),v=luaL_checkinteger(l,3);
 if(s<1||s>16||k<0||k>127||v<0||v>127)return luaL_error(l,"note(channel,key,velocity)");
 if(v)rig.ensure(s);
 lua_pushstring(l,rig.p.play(s,v?144:128,k,v)?"ok":"refused");return 1;
}
static int panel(lua_State *l){lua_pushstring(l,action("panel"));return 1;}
static int patch(lua_State *l){
 char line[24]="patch";
 if(lua_gettop(l))snprintf(line,sizeof line,"patch %d",int(luaL_checkinteger(l,1)));
 lua_pushstring(l,action(line));return 1;
}
static int status(lua_State *l){lua_pushstring(l,action("state"));return 1;}
static const char *run(const char *code){
 used=0;
 lua_State *l=lua_newstate(alloc,nullptr);
 if(!l)return "Lua memory";
 lua_register(l,"panel",panel);lua_register(l,"patch",patch);lua_register(l,"note",note);lua_register(l,"scan",scan);lua_register(l,"state",status);
 lua_sethook(l,limit,LUA_MASKCOUNT,2000);
 int rc=luaL_loadbufferx(l,code,strlen(code),"phone","t");
 if(!rc)rc=lua_pcall(l,0,1,0);
 const char *v=lua_tostring(l,-1);
 snprintf(reply,sizeof reply,"%s",v?v:rc?"Lua error":"ok");
 lua_close(l);return reply;
}
}
#if defined(NATIVE_PHONE) || defined(TEST_SHELL)
namespace phone {
static lua_State *shell;
static void leave(){
 if(shell)lua_close(shell);
 shell=nullptr;
}
static void append(const char *text){
 size_t n=strlen(reply);
 snprintf(reply+n,sizeof(reply)-n,"%s",text);
}
static int show(lua_State *l){
 for(int j=1;j<=lua_gettop(l);j++){
   if(j>1)append("\t");
   const char *s=lua_tostring(l,j);
   append(s?s:lua_isboolean(l,j)?(lua_toboolean(l,j)?"true":"false"):luaL_typename(l,j));
 }
 append("\r\n");return 0;
}
static int setup(lua_State *l){
 lua_register(l,"panel",panel);lua_register(l,"patch",patch);lua_register(l,"note",note);lua_register(l,"state",status);
 lua_register(l,"scan",scan);lua_register(l,"print",show);return 0;
}
static const char *interactive(const char *line){
 if(!shell){
   used=0;shell=lua_newstate(alloc,nullptr);
   if(!shell)return "Lua memory";
   lua_pushcfunction(shell,setup);
   if(lua_pcall(shell,0,0,0)){leave();return "Lua memory";}
   return "Lua 5.4 | print, note, state, scan, panel, patch | exit to return";
 }
 if(!strcmp(line,"exit") || !strcmp(line,".exit")){leave();return "ready";}
 if(!strcmp(line,"panic") || !strcmp(line,"mute"))return action(line);
 reply[0]=0;
 char expr[256];
 if(*line=='='){snprintf(expr,sizeof expr,"return %s",line+1);line=expr;}
 lua_settop(shell,0);
 lua_sethook(shell,limit,LUA_MASKCOUNT,2000);
 int rc=luaL_loadbufferx(shell,line,strlen(line),"cdc","t");
 if(!rc)rc=lua_pcall(shell,0,LUA_MULTRET,0);
 if(rc){auto s=lua_tostring(shell,-1);append(s?s:"Lua error");}
 else if(lua_gettop(shell)){
   int n=lua_gettop(shell);
   lua_pushcfunction(shell,show);lua_insert(shell,1);
   if(lua_pcall(shell,n,0,0))append("Lua result error");
 }
 lua_settop(shell,0);
 size_t n=strlen(reply);if(n>=2 && reply[n-2]=='\r')reply[n-2]=0;
 return reply;
}
}
#endif
