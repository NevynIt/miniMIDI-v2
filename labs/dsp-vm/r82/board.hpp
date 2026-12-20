// Single-core digital sink. No USB, PIO, audio, storage or shared wires.
#include "trial.hpp"
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/watchdog.h"
#include "hardware/structs/systick.h"

extern "C" {
char __uninitialized_ram(r82_uid)[17];
volatile unsigned proof[8];
extern unsigned char __StackTop;
extern unsigned char __StackBottom;
}
static constexpr char expected[]="5044187888936B1C";
[[noreturn]] static void leave() {
    watchdog_reboot(0,0,10);
    for(;;) tight_loop_contents();
}

namespace heap {
struct Allocation { void *p; size_t n; };
Allocation allocations[384];
unsigned used,peak,ops;
}
void *operator new(size_t n) {
    auto p=std::malloc(n);
    if(p) for(auto &a:heap::allocations) if(!a.p){
        a={p,n};
        heap::used+=n;
        ++heap::ops;
        heap::peak=std::max(heap::peak,heap::used);
        return p;
    }
    leave();
}
void operator delete(void *p) noexcept {
    if(!p) return;
    for(auto &a:heap::allocations) if(a.p==p){
        heap::used-=a.n;
        ++heap::ops;
        a={};
        std::free(p);
        return;
    }
    leave();
}
void operator delete(void *p,size_t) noexcept { ::operator delete(p); }
void *operator new[](size_t n) { return ::operator new(n); }
void operator delete[](void *p) noexcept { ::operator delete(p); }
void operator delete[](void *p,size_t) noexcept { ::operator delete(p); }

namespace {
constexpr unsigned dye=0x5ca1ab1e;
uintptr_t bottom(){return reinterpret_cast<uintptr_t>(&__StackBottom)+64;}
uintptr_t top(){return reinterpret_cast<uintptr_t>(&__StackTop);}
__attribute__((noinline)) void mark() {
    uintptr_t sp;
    asm volatile("mrs %0, msp" : "=r"(sp) :: "memory");
    if(sp<=bottom()+128 || sp>top() || top()-bottom()!=32768-64) leave();
    for(auto p=bottom();p<sp-64;p+=4) *reinterpret_cast<volatile unsigned*>(p)=dye;
}
__attribute__((noinline)) unsigned depth() {
    auto p=bottom();
    while(p<top() && *reinterpret_cast<volatile unsigned*>(p)==dye) p+=4;
    if(p==bottom()) leave();
    return top()-p;
}
struct Timer {
    unsigned used,ops;
    void begin() {
        used=heap::used;
        heap::peak=used;
        mark();
    }
    void loaded(trial::Row &r) {
        r.stackLoad=depth();
        r.live=heap::used-used;
        r.loadPeak=heap::peak-used;
        ops=heap::ops;
        mark();
    }
    inline unsigned read() {
        asm volatile("" ::: "memory");
        unsigned t=systick_hw->cvr;
        asm volatile("" ::: "memory");
        return t;
    }
    void service() { watchdog_update(); }
    void rendered(trial::Row &r) {
        r.stackRender=depth();
        r.renderOps=heap::ops-ops;
    }
    void finished() { if (heap::used!=used) leave(); }
};
void execute(const uint8_t *cmd) {
    static unsigned count=0;
    trial::Row r{};
    r.path=cmd[0];
    r.scene=cmd[1];
    r.width=cmd[2];
    r.notes=cmd[3];
    if(r.path>=trial::End || (r.width!=32 && r.width!=64) ||
       (r.path<trial::Paths ? (r.scene>=ref::Count || r.notes) :
       (r.scene!=ref::Count || !r.notes || r.notes>(r.path==trial::WideVM?16u:48u)))) leave();
    Timer timer{};
    trial::runOne(r,timer);
    r.count=++count;
    r.checksum=trial::seal(r);
    uart_write_blocking(uart0,reinterpret_cast<uint8_t*>(&r),sizeof r);
}
}

int main() {
    timer_hw->dbgpause=0;
    watchdog_enable(4500,false);
    proof[0]=0x52383201;
    proof[1]=clock_get_hz(clk_sys);
    proof[2]=clock_get_hz(clk_peri);
    proof[3]=std::memcmp(expected,r82_uid,sizeof expected);
    if(std::memcmp(expected,r82_uid,sizeof expected)!=0 || clock_get_hz(clk_sys)!=125000000) leave();
    for(unsigned pin:{26u,27u}) {gpio_init(pin);gpio_pull_up(pin);}
    for(int k=0;k<2;k++){
        busy_wait_ms(1);
        if(gpio_get_all()&(3u<<26)) leave();
    }
    proof[0]=0x52383202;
    systick_hw->csr=0;
    systick_hw->rvr=0xffffff;
    systick_hw->cvr=0;
    systick_hw->csr=5;
    unsigned begin=time_us_32();
    while(time_us_32()==begin) tight_loop_contents();
    begin=time_us_32();
    unsigned tick=systick_hw->cvr;
    while(time_us_32()-begin<5000) tight_loop_contents();
    proof[4]=(tick-systick_hw->cvr)&0xffffff;
    proof[5]=uart_init(uart0,115200);
    gpio_pull_up(1);
    gpio_set_function(0, GPIO_FUNC_UART);
    gpio_set_function(1, GPIO_FUNC_UART);
    uart_set_fifo_enabled(uart0,true);
    proof[0]=0x52383203;
    bool asked=false;
    unsigned last=time_us_32();
    const auto start=last;
    while(time_us_32()-last<15000000 && time_us_32()-start<540000000){
        watchdog_update();
        if(!uart_is_readable(uart0)) continue;
        char c=uart_getc(uart0);
        proof[6]=c;
        if(c=='?') {
            asked=true;
            uart_puts(uart0,"R82 A 5044187888936B1C 125000000 RAM\n");
        } else if(asked && c=='!'){
            uint8_t bytes[5];
            uart_read_blocking(uart0,bytes,5);
            if((bytes[0]^bytes[1]^bytes[2]^bytes[3]^0x82)!=bytes[4]) leave();
            execute(bytes);
            proof[7]=proof[7]+1;
        } else if(c=='X') leave();
        else continue;
        last=time_us_32();
    }
    leave();
}
