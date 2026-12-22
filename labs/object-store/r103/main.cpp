// Alpha only. RAM-only diagnostic, no host, flash, audio, bus or display service.
// UART0 via P2. Timeout or "reboot" returns to the installed R105.
#include <cstdio>
#include <cstring>
#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "pico/unique_id.h"
#include "hardware/structs/io_bank0.h"
#include "hardware/watchdog.h"

static char uid[17];
static unsigned outputs(unsigned start) {
    unsigned mask = 0;
    for (unsigned i=0; i<4; ++i)
        if (io_bank0_hw->io[start+i].status & IO_BANK0_GPIO0_STATUS_OETOPAD_BITS)
            mask |= 1u << i;
    return mask;
}

static unsigned raw() {
    unsigned v=0;
    for (unsigned p=10; p<=13; ++p)
        if (io_bank0_hw->io[p].status & IO_BANK0_GPIO0_STATUS_INFROMPAD_BITS)
            v |= 1u << (p-10);
    return v;
}

// Weak pulls only. CS stays pulled high. Sample each pin independently,
// including a separate input-buffer disable/enable cycle on this A2.
static void inputs(char *buf, size_t cap) {
    for (unsigned p=13; p>=10; --p) {
        gpio_init(p);
        gpio_set_pulls(p,p==13,p!=13);
    }
    unsigned count=0, changed=0, oe=0;
    char trace[16]={};
    for (int step=0; step<8; ++step) {
        for (unsigned p=10; p<=12; ++p) {
            gpio_set_input_enabled(p,false);
            bool up = step==7 || (step==int(1+2*(p-10)));
            gpio_set_pulls(p,up,!up);
        }
        busy_wait_ms(4);
        for (unsigned p=10; p<=12; ++p)
            gpio_set_input_enabled(p,true);
        busy_wait_ms(3);
        auto first=raw();
        trace[step]="0123456789abcdef"[first];
        for (unsigned n=0; n<250; ++n) {
            changed |= first^raw();
            oe |= outputs(10);
            count++;
            busy_wait_us(4);
        }
    }
    snprintf(buf,cap,"INPUT gp13..10=%s changes=%x n=%u sd_oe=%x audio_oe=%x",trace,changed,count,oe,outputs(18));
}

int main() {
    static_assert(!PICO_RP2350A);
    for (unsigned p=18; p<=21; ++p) {gpio_init(p); gpio_pull_down(p);}
    watchdog_enable(2500,true);
    pico_get_unique_board_id_string(uid,sizeof uid);
    if (strcmp(uid,"A1257247063E2178") || outputs(18)) reset_usb_boot(0,0);
    uart_init(uart0,115200);
    gpio_pull_up(33);
    gpio_set_function(32,GPIO_FUNC_UART);
    gpio_set_function(33,GPIO_FUNC_UART);
    char line[40]={}, buf[300]={};
    unsigned n=0;
    auto stop=make_timeout_time_ms(90000);
    while (!time_reached(stop)) {
        watchdog_update();
        if (!uart_is_readable(uart0)) continue;
        char c=uart_getc(uart0);
        if (c=='\r') continue;
        if (c!='\n') {if (n<sizeof(line)-1) line[n++]=c; continue;}
        line[n]=0; n=0;
        if (!line[0]) continue;
        bool reboot=!strcmp(line,"reboot"), rom=!strcmp(line,"bootsel");
        if (!strcmp(line,"id"))
            snprintf(buf,sizeof buf,"LINK 1.0 uid=%s via=uart build=R103 audio_oe=%x sd_oe=%x",uid,outputs(18),outputs(10));
        else if (reboot || rom) snprintf(buf,sizeof buf,"OK %s %s",line,uid);
        else if (outputs(18) || outputs(10)) break;
        else if (!strcmp(line,"inputs")) inputs(buf,sizeof buf);
        else strcpy(buf,"ERR");
        uart_puts(uart0,buf);
        uart_putc_raw(uart0,'\n');
        uart_tx_wait_blocking(uart0);
        if (rom) reset_usb_boot(0,0);
        if (reboot) break;
    }
    watchdog_reboot(0,0,10);
    for (;;) tight_loop_contents();
}
