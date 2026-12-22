#pragma once
#include "halo.hpp"
#include "hardware/i2c.h"
#include "pico/stdlib.h"
namespace halo {
// Exclusive I2C1 on GP2/3. No waiting on a wire, IRQ or peer inside poll.
// 16 FIFO entries per direction. Limit outstanding read requests to 16.
struct Bus {
    enum Status { Idle, Writing, Gap, Reading, Done, Nack, Timeout };
    Status status=Idle;
    Packet tx{},rx{};
    u32 started=0, pause=0;
    unsigned sent=0,got=0;
    static constexpr u32 timeout_us=25000;
    void begin(){
        i2c_init(i2c1,100000);
        auto h=i2c_get_hw(i2c1);
        h->enable=0; h->tar=Address; h->enable=1;
        for(unsigned pin=2;pin<=3;pin++){
            gpio_pull_up(pin); gpio_set_function(pin,GPIO_FUNC_I2C);
        }
        status=Idle;
    }
    bool busy() const { return status==Writing || status==Gap || status==Reading; }
    bool start(const Packet& q){
        if(busy()) return false;
        tx=q; rx={}; sent=got=0; started=time_us_32();
        status=Writing; return true;
    }
    Status fail(Status why){
        i2c_deinit(i2c1);
        begin();
        return status=why;
    }
    Status poll(){
        if(!busy()) return status;
        const u32 now=time_us_32();
        if(now-started>=timeout_us) return fail(Timeout);
        auto h=i2c_get_hw(i2c1);
        if(h->raw_intr_stat & I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS) return fail(Nack);
        if(status==Gap){
            if(now-pause<1000) return status;
            status=Reading; sent=0;
        }
        if(status==Reading){
            for(unsigned n=0;n<16 && h->rxflr && got<sizeof rx;n++)
                reinterpret_cast<u8*>(&rx)[got++]=h->data_cmd;
        }
        for(unsigned n=0;n<16 && sent<sizeof tx && h->txflr<16;n++){
            if(status==Reading && sent-got>=16) break;
            unsigned v=status==Writing ? reinterpret_cast<const u8*>(&tx)[sent] : I2C_IC_DATA_CMD_CMD_BITS;
            if(++sent==sizeof tx) v|=I2C_IC_DATA_CMD_STOP_BITS;
            h->data_cmd=v;
        }
        if(sent==sizeof tx && (h->raw_intr_stat & I2C_IC_RAW_INTR_STAT_STOP_DET_BITS)){
            if(status==Reading && got!=sizeof rx) return status;
            (void)h->clr_stop_det;
            if(h->raw_intr_stat & I2C_IC_RAW_INTR_STAT_TX_ABRT_BITS) return fail(Nack);
            pause=now;
            status=status==Writing?Gap:Done;
        }
        return status;
    }
};
}
