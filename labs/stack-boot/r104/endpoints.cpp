#include "halo.hpp"
#include "pico/stdlib.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/i2c.h"
#include <cstdio>
using namespace halo;

static unsigned outputs(){
    unsigned bits=0;
    for(unsigned pin=4;pin<=21;pin++)
        if(io_bank0_hw->io[pin].status & IO_BANK0_GPIO0_STATUS_OETOPAD_BITS)
            bits|=1u<<pin;
    return bits;
}

#if PICO_RP2040
#include "pico/i2c_slave.h"
#include "pico/rand.h"
#include "hardware/sync.h"
static u32 generation;
static Packet rx,tx;
static unsigned received,pos;
static volatile unsigned jobs,bad;
static void handle(i2c_inst_t* bus,i2c_slave_event_t ev){
    if(ev==I2C_SLAVE_RECEIVE){
        auto byte=i2c_read_byte_raw(bus);
        if(received<sizeof rx) reinterpret_cast<u8*>(&rx)[received++]=byte;
        if(received==sizeof rx){
            tx=compose(rx,generation);
            if(tx.kind==Answer) ++jobs;
            if(!tx.kind) ++bad;
            received++;
        }
    }else if(ev==I2C_SLAVE_REQUEST){
        i2c_write_byte_raw(bus,pos<sizeof tx ? reinterpret_cast<u8*>(&tx)[pos++] : 0);
    }else{
        if(received && received<=sizeof rx){tx={};++bad;}
        received=pos=0;
    }
}
extern "C" void service_init(){
    generation=get_rand_32();
    if(!generation) generation=1;
    i2c_init(i2c1,100000);
    for(unsigned p=2;p<=3;p++){gpio_pull_up(p);gpio_set_function(p,GPIO_FUNC_I2C);}
    i2c_slave_init(i2c1,Address,handle);
}
extern "C" void service_end(){
    i2c_slave_deinit(i2c1);
    for(unsigned p=2;p<=3;p++) gpio_init(p);
    i2c_deinit(i2c1);
}
extern "C" bool service_command(char* s,char* out,unsigned n){
    if(strcmp(s,"halo")) return false;
    snprintf(out,n,"D boot=%08x jobs=%u bad=%u oe=%u\n",unsigned(generation),jobs,bad,outputs());
    return true;
}
#else
#include "bus.hpp"
static Bus bus;
static Client client;
#include "rehearsal.hpp"
static unsigned bar;
static u32 last_us,peak,calls;
extern "C" void service_init(){bus.begin();}
extern "C" void service_end(){
    for(unsigned p=2;p<=3;p++) gpio_init(p);
    i2c_deinit(i2c1);
}
// Diagnostic driver only. APC calls Bus::poll once per foreground turn.
static Bus::Status exchange(const Packet& q,bool freeze=false){
    peak=calls=0;
    bus.start(q);
    while(bus.busy()){
        auto t=time_us_32();
        bus.poll();
        auto cost=time_us_32()-t;
        if(cost>peak) peak=cost;
        calls++;
        if(freeze && bus.status==Bus::Gap) sleep_ms(26);
        else if(bus.busy()) busy_wait_us_32(80);
    }
    last_us=time_us_32()-bus.started;
    return bus.status;
}
extern "C" bool service_command(char* s,char* out,unsigned n){
    if(rehearsal(s,out,n)) return true;
    if(!strcmp(s,"halo")){
        snprintf(out,n,"A boot=%08x bar=%u oe=%u\n",unsigned(client.boot),bar,outputs());
        return true;
    }
    const char* result="";
    Packet delivered{};
    unsigned dup=0;
    if(!strcmp(s,"sync")){
        if(exchange(client.hello(104))==Bus::Done && client.bind(bus.rx)) result="BOUND";
        else result="OFFLINE";
    }else{
        const char* choices[]={"soft","strong","duplicate","late","lost","crc","scene","stop","panic","timeout","badreq"};
        bool known=false;
        for(auto v:choices) if(!strcmp(s,v)) known=true;
        if(!known) return false;
        Note held[]={{62,72,0,0},{65,68,0,0},{69,70,0,0},{72,110,0,0}};
        const bool strong=!strcmp(s,"strong");
        const auto boundary=!strcmp(s,"late")?288u:48000u;
        ++bar;
        if(!client.request(104,7,bar,boundary,held,strong?4:3)){
            snprintf(out,n,"UNBOUND\n");return true;
        }
        auto q=client.query;
        if(!strcmp(s,"badreq")) q.notes[0].key^=1;
        auto transfer=exchange(q,!strcmp(s,"timeout"));
        u32 now=last_us*48/1000;
        if(transfer!=Bus::Done || !strcmp(s,"lost")){
            client.cancel();
            result=transfer==Bus::Timeout?"TIMEOUT":transfer==Bus::Nack?"NACK":"LOST";
        }else{
            auto p=bus.rx;
            if(!strcmp(s,"crc")) p.notes[0].key^=1;
            auto answer=client.receive(p,now);
            if(!strcmp(s,"duplicate")) dup=client.receive(p,now)==Duplicate;
            if(!strcmp(s,"scene")||!strcmp(s,"stop")||!strcmp(s,"panic")) client.cancel();
            if(client.take(delivered,now)) result="PLAY";
            else result=answer==Late?"LATE":answer==Invalid?"INVALID":answer==Stale?"STALE":"CANCEL";
            client.cancel();
        }
    }
    int k=snprintf(out,n,"%s boot=%08x bar=%u id=%u us=%u max=%u polls=%u dup=%u count=%u",result,
        unsigned(bus.rx.tag.boot),bar,unsigned(client.seq),unsigned(last_us),unsigned(peak),calls,dup,delivered.count);
    for(unsigned i=0;i<delivered.count && k>0 && unsigned(k)<n;i++){
        auto v=delivered.notes[i];
        k+=snprintf(out+k,n-k," %u,%u,%u,%u",v.key,v.velocity,v.step,v.length);
    }
    if(k>0 && unsigned(k+1)<n){out[k]='\n';out[k+1]=0;}
    return true;
}
#endif
