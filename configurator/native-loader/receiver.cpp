// Trusted offline images only. The browser resolves all symbols before transfer.
// The only writable code range is the second 64 KiB of internal SRAM.
#include "abi.hpp"
#ifdef MM_DESIGNER
#include "boot.hpp"
#endif
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"
#include <cstdio>
#include <cstring>

extern "C" { void identify(); extern char uid[17], __bss_end__; }
using mm::u8;
using mm::u32;
namespace {
#if PICO_RP2040
constexpr u8 chip=1;
constexpr char target[]="rp2040";
#else
constexpr u8 chip=2;
constexpr char target[]="rp2350";
#endif
constexpr u32 start=0x20010000, end=0x20020000;
constexpr unsigned chunk=256;
static mm::Frame frame;
static mm::Entry installed;
static bool live;
static char line[2*chunk+64];
static char response[2*chunk+1];
struct Transfer {
    u8 *dest;
    u32 count, length, pc;
    mm::File *file;
};
static Transfer write;
static u32 crc(u32 sum,const void* bytes,u32 n) {
    auto p=static_cast<const u8*>(bytes);
    while(n--){
        sum^=*p++;
        for(int i=0;i<8;i++) sum=(sum>>1)^((0u-(sum&1u))&0xedb88320u);
    }
    return sum;
}
// MM2G v1. The input file is one flat image, a list of offsets and a 24-byte tail.
// All absolute references are aligned 32-bit words. Local branches stay relative.
static u32 le16(const u8* p) { return p[0] | (u32(p[1]) << 8); }
static u32 le32(const u8* p) { return le16(p) | (le16(p+2) << 16); }
static struct Placement { u32 base,bytes,count,us; } placed;
static bool relocate(u8* image,u32 size) {
    if(size<26) return false;
    const u8* tail=image+size-24;
    if(le32(tail)!=0x47324d4d || le32(tail+4)!=mm::abi ||
       tail[8]!=chip || tail[9]<1 || tail[9]>3) return false;
    const u32 n=le16(tail+10),origin=le32(tail+12),entry=le32(tail+16),length=le32(tail+20);
    const u32 base=reinterpret_cast<uintptr_t>(image);
    if(origin<start || origin>=end || (origin&2047) || size>end-origin ||
       length<2 || length>size-24 || length+2*n!=size-24 || !(entry&1) || entry>=length) return false;
    u32 next=0;
    for(u32 i=0;i<n;++i) {
        const u32 off=le16(image+length+2*i);
        if((off&3) || off<next || off+4>length) return false;
        const u32 value=le32(image+off);
        if(value<origin || value>origin+length) return false;
        const u32 pointer=base+(value-origin);
        memcpy(image+off,&pointer,sizeof pointer);
        next=off+4;
    }
    placed={base,length,n,0};
    frame.version=mm::abi;
    frame.format=tail[9];
    __dsb(); __isb();
    installed=reinterpret_cast<mm::Entry>(base+entry);
    return true;
}
static int digit(char c) {
    if(c>='0'&&c<='9') return c-'0';
    if(c>='a'&&c<='f') return c-'a'+10;
    return -1;
}
static bool number(const char* text,u32& result) {
    result=0;
    unsigned n=0;
    for(;*text;++text){
        int d=digit(*text);
        if(d<0||++n>8) return false;
        result=result*16+d;
    }
    return n!=0;
}
static bool decode(const char* text,u8* dest,u32 count) {
    if(strlen(text)!=count*2) return false;
    for(unsigned i=0;i<count*2;i++) if(digit(text[i])<0) return false;
    for(unsigned i=0;i<count;i++) dest[i]=digit(text[i*2])*16+digit(text[i*2+1]);
    return true;
}
static void encode(char* out,const u8* p,unsigned n) {
    const char* digits="0123456789abcdef";
    for(unsigned i=0;i<n;i++){
        *out++=digits[p[i]>>4]; *out++=digits[p[i]&15];
    }
    *out=0;
}
static int execute(u32 op,u32 code,u32 value,u32& elapsed) {
    frame.op=op;
    frame.command=static_cast<int>(code);
    frame.value=static_cast<int>(value);
    frame.micros=time_us_32();
    const int result=installed(&frame);
    elapsed=time_us_32()-frame.micros;
    if(op==mm::Init && result==0) live=true;
    if(op==mm::Stop && result==0) live=false;
    if(op==mm::Process && result==0) frame.block++;
    return result;
}
#ifdef MM_DESIGNER
// USB input stays idle at boot. Only an explicit preview runs the saved commands.
static mm::Boot preset;
static bool restore() {
    constexpr u32 offset=0x10000;
    const auto* p=reinterpret_cast<const u8*>(XIP_BASE+offset);
    if (reinterpret_cast<uintptr_t>(&__bss_end__)>start ||
        !mm::parseBoot(preset,p,PICO_FLASH_SIZE_BYTES-offset,chip,crc)) return false;
    installed=nullptr;
    auto* dest=reinterpret_cast<u8*>(preset.address);
    memset(&frame,0,sizeof(frame));
    memcpy(dest,preset.group,preset.size);
    if(!relocate(dest,preset.size)) return false;
    frame.params[0]=50;
    frame.reserved=reinterpret_cast<uintptr_t>(preset.media);
    memcpy(frame.audio[0].bytes,preset.commands+8*preset.count,128);
    for(unsigned i=0;i<2;++i){
        frame.files[i].size=preset.mount[i];
        memcpy(frame.files[i].bytes,preset.files+(i?preset.mount[0]:0),preset.mount[i]);
    }
    return true;
}
// A client clocks one 512-sample packet at a time. Nothing runs unattended.
// Only an installed Q15 module that answers the panel handshake may stream.
static bool panel;
static u32 lastPacket;
static const char* quiet(){
    u32 us=0;
    if(panel)execute(mm::Stop,0,0,us);
    panel=false;
    return "OK";
}
static const char* enterPanel(){
    if(live||write.dest)return "ERR busy";
    if(!restore()||frame.format!=mm::Q15)return "ERR image";
    u32 us=0;
    if(execute(mm::Init,0,0,us))return "ERR init";
    if(execute(mm::Service,0,0,us)||execute(mm::Command,0x415043,1,us)||frame.result!=0x41504331){
        execute(mm::Stop,0,0,us);
        return "ERR install APC instrument";
    }
    lastPacket=time_us_32();
    panel=true;
    return "APC1 48000 512";
}
static const char* tick(const char* hex){
    if(!panel||!live)return "ERR inactive";
    u8 events[240];
    unsigned n=strlen(hex);
    if((n&7)||n>sizeof(events)*2||!decode(hex,events,n/2))return "ERR events";
    u32 us=0,peak=0;
    for(unsigned i=0;i<n/2;i+=4){
        const unsigned code=events[i]*65536u+events[i+1]*256u+events[i+2];
        if(execute(mm::Command,code,events[i+3],us))return "ERR event";
    }
    static u8 packet[8+384+1024];
    memcpy(packet,"APC1",4);
    for(unsigned i=0;i<16;++i){
        if(execute(mm::Process,0,0,us)){quiet();return "ERR process";}
        if(us>peak)peak=us;
        memcpy(packet+392+i*64,frame.audio[1].bytes,64);
    }
    memcpy(packet+4,&peak,4);
    memcpy(packet+8,frame.midi[0].notes,128);
    memcpy(packet+136,frame.midi[1].notes,128);
    memcpy(packet+264,frame.audio[3].bytes,128);
    stdio_put_string(reinterpret_cast<const char*>(packet),sizeof packet,false,false);
    lastPacket=time_us_32();
    return nullptr;
}
static const char* preview(){
    if(live||write.dest) return "ERR busy";
    if(!restore()) return "ERR preset";
    u32 us=0;
    if(execute(mm::Init,0,0,us)) return "ERR init";
    bool ok=!execute(mm::Service,0,0,us);
    for(u32 i=0;ok&&i<preset.count;i++){
        const auto* p=preset.commands+8*i;
        ok=!execute(mm::Command,mm::word(p),mm::word(p+4),us);
    }
    u32 total=0,peak=0,late=0,sum=~0u;
    const unsigned blocks=preset.media?(mm::word(preset.media+12)+31)/32:750;
    for(unsigned i=0;ok&&i<blocks;i++){
        watchdog_update();
        ok=!execute(mm::Process,0,0,us);
        total+=us;
        if(us>peak) peak=us;
        late+=us>=667;
        sum=crc(sum,frame.audio[1].bytes,128);
        sum=crc(sum,frame.midi[0].notes,128);
    }
    if(execute(mm::Stop,0,0,us)||!ok) return "ERR preview";
    printf("B %u %08x %u %u %u\n",blocks,~sum,total,peak,late);
    return nullptr;
}
#endif
static bool all(char** tokens,u32* numbers,int count) {
    for(int i=0;i<count;i++) if(!number(tokens[i],numbers[i])) return false;
    return true;
}
static const char* request(char* text) {
    char* args[8];
    int n=0;
    for(char* t=strtok(text," ");t;t=strtok(nullptr," ")){
        if(n==8) return "ERR syntax";
        args[n++]=t;
    }
    if(!n) return "ERR syntax";
    auto is=[&](const char* name,int arity){return n==arity+1 && !strcmp(args[0],name);};
#ifdef MM_DESIGNER
    if(is("quiet",0))return quiet();
    if(is("panel",0))return enterPanel();
    if(is("tick",0)||is("tick",1))return tick(n==2?args[1]:"");
    if(panel&&!is("id",0))return "ERR panel active";
    if(is("preview",0)) return preview();
#endif
    if(is("id",0)){
        printf("MM2 %s %s %08x %u %u\n",target,uid,mm::abi,installed!=nullptr,live);
        return nullptr;
    }
    if(is("bootsel",0)||is("reboot",0)){
        puts("OK"); sleep_ms(100);
        if(args[0][0]=='b') reset_usb_boot(0,0);
        watchdog_reboot(0,0,10);
        for(;;) tight_loop_contents();
    }
    u32 x[5]{};
    if(is("cancel",0)){write={};return "OK";}
    if(is("group",4)){
        if(live||write.dest) return "ERR busy";
        if(strcmp(args[1],target)||!all(args+2,x,3)||x[0]!=mm::abi) return "ERR target";
        const u32 base=x[1],size=x[2];
        if(base<start||base>=end||(base&2047)||size<26||size>end-base) return "ERR layout";
        installed=nullptr;
        placed={};
        memset(&frame,0,sizeof(frame));
        write={reinterpret_cast<u8*>(base),0,size,0,nullptr};
        return "OK";
    }
    if(is("position",0)){
        if(!installed||write.dest||live||!placed.bytes) return "ERR inactive";
        const u32 check=~crc(~0u,reinterpret_cast<u8*>(placed.base),placed.bytes);
        printf("P %08x %08x %u %u %08x\n",placed.base,reinterpret_cast<uintptr_t>(installed),
               placed.count,placed.us,check);
        return nullptr;
    }
    if(is("load",6)){
        if(live||write.dest) return "ERR busy";
        if(strcmp(args[1],target)||!all(args+2,x,5)||x[0]!=mm::abi) return "ERR target";
        const u32 fmt=x[1], base=x[2], len=x[3], pc=x[4];
        if(fmt<1||fmt>3||base<start||base>=end||(base&2047)||len<2||len>end-base||
           !(pc&1)||pc<=base||pc>=base+len) return "ERR layout";
        installed=nullptr;
        memset(&frame,0,sizeof(frame));
        placed={};
        frame.version=mm::abi;frame.format=fmt;
        write={reinterpret_cast<u8*>(base),0,len,pc,nullptr};
        return "OK";
    }
    if(is("file",2)){
        if(live||write.dest||!installed) return "ERR busy";
        if(!all(args+1,x,2)||x[0]>=2||x[1]>sizeof(mm::File::bytes)) return "ERR file";
        auto* f=&frame.files[x[0]];
        f->size=0;
        write={f->bytes,0,x[1],0,f};
        return "OK";
    }
    if(is("data",2)){
        if(!write.dest||!number(args[1],x[0])||x[0]!=write.count) return "ERR offset";
        const u32 length=strlen(args[2])/2;
        if(!length||length>chunk||length>write.length-write.count||
           !decode(args[2],write.dest+write.count,length)) return "ERR data";
        write.count+=length;
        return "OK";
    }
    if(is("commit",1)){
        if(!write.dest||write.count!=write.length||!number(args[1],x[0])) return "ERR incomplete";
        const auto image=write;
        write={};
        if(~crc(~0u,image.dest,image.length)!=x[0]) return "ERR crc";
        if(image.file) image.file->size=image.length;
        else if(!image.pc){
            const u32 before=time_us_32();
            if(!relocate(image.dest,image.length)) return "ERR relocation";
            placed.us=time_us_32()-before;
        }else {
            __dsb();__isb();
            installed=reinterpret_cast<mm::Entry>(image.pc);
        }
        return "OK";
    }
    if(!installed||write.dest) return "ERR inactive";
    if(is("input",2)){
        if(!number(args[1],x[0])||x[0]>2) return "ERR input";
        auto* dest=x[0]==0?frame.audio[0].bytes:x[0]==1?frame.midi[0].notes:reinterpret_cast<u8*>(frame.params);
        return decode(args[2],dest,x[0]==2?16:128)?"OK":"ERR input";
    }
    if(is("call",3)){
        if(!all(args+1,x,3)||x[0]<mm::Init||x[0]>mm::Stop) return "ERR op";
        if((x[0]==mm::Init)==live) return "ERR lifecycle";
        if(x[0]==mm::Init) frame.block=0;
        u32 elapsed=0;
        const int ret=execute(x[0],x[1],x[2],elapsed);
        encode(response,frame.audio[1].bytes,128);
        encode(response+256,frame.midi[0].notes,128);
        printf("R %d %d %d %u %u %u %s\n",ret,frame.status,frame.result,frame.leds,frame.block,elapsed,response);
        return nullptr;
    }
    if(is("blocks",1)){
        if(!live||!number(args[1],x[0])||!x[0]||x[0]>4096) return "ERR blocks";
        u32 total=0,peak=0,late=0,sum=~0u;
        for(u32 i=0;i<x[0];i++){
            watchdog_update();
            u32 us=0;
            if(execute(mm::Process,0,0,us)) return "ERR processing";
            total+=us;
            if(us>peak) peak=us;
            late+=us>=667;
            sum=crc(sum,frame.audio[1].bytes,128);
            sum=crc(sum,frame.midi[0].notes,128);
        }
        printf("B %u %08x %u %u %u\n",frame.block,~sum,total,peak,late);
        return nullptr;
    }
    return "ERR syntax";
}
}
int main(){
    identify();
    watchdog_enable(5000,false);
    stdio_init_all();
#ifdef MM_DESIGNER
    restore();
#endif
    unsigned n=0;
    for(;;){
        watchdog_update();
        int c=getchar_timeout_us(1000);
#ifdef MM_DESIGNER
        if(panel&&(!stdio_usb_connected()||time_us_32()-lastPacket>2000000u))quiet();
#endif
        if(!stdio_usb_connected()){n=0;write={};continue;}
        if(c<0||c=='\r') continue;
        if(c=='\n'){
            if(n>=sizeof(line)) puts("ERR length");
            else if(n){
                line[n]=0;
                if(reinterpret_cast<uintptr_t>(&__bss_end__)>start) puts("ERR resident");
                else if(const char* result=request(line)) puts(result);
            }
            n=0;
        }else if(c<32||c>126||n>=sizeof(line)-1) n=sizeof(line);
        else line[n++]=c;
    }
}
