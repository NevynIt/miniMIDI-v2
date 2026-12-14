#include "core.h"

#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", \
    __func__,__LINE__,#x); return false; } } while (0)

enum injection {
    CLEAN, CHIP_B1, SLOW_CLOCK, STALE_ABORT, STALE_DONE, DOUBLE_BANK, WRONG_LEN,
    OLD_PENDING, OLD_QUEUE, OLD_REF, WRONG_OLD, CHANGED_PAYLOAD, UNTOUCHED_P1,
    STALE_TICKET, LOST_REQ, NO_DONE, CLOCK_STUCK, TIME_CROSSED, BAD_DONE,
    HW_COMPLETE, RAW_SETUP, RAW_RESET, SYS_DRIFT, BAD_READBACK, RETIRE_BUSY,
    CLASS_DRIFT, CLASS_LATE, RELEASE_FAILED, RELEASE_STILL_SET, COUNT
};
struct fixture {
    mm_pcm1 d;
    enum injection fault;
    uint32_t req, done, ep, bank, writes, data_reads, abort_calls, release_calls;
    uint32_t held_polls;
    bool dcd, busy, retired;
    uint8_t bytes[96];
};

static struct wd_sample sample(void *ctx)
{
    struct fixture *f=ctx;
    mm_pcm1 *d=&f->d;
    if (f->fault!=CLOCK_STUCK) d->fake_us += 1;
    struct wd_sample s={.abort_req=f->req,.abort_done=f->done,.ep_ctrl=f->ep,
        .bank_ctrl=f->bank,.config=d->words[P1_W_CONFIG],.setup=d->setup_seq,
        .flags=WD_Q_EMPTY|WD_BUS_QUIET|WD_CLOCK_OK,.us=d->fake_us};
    s.flags |= f->dcd ? WD_DCD_LIVE : WD_DCD_IDLE;
    if (f->busy) s.flags |= WD_USBD_BUSY | WD_USBD_CLAIM;
    if (f->fault==DOUBLE_BANK) s.ep_ctrl |= WD_EP_DOUBLE;
    if (f->fault==WRONG_LEN) s.bank_ctrl ^= 1u;
    if (f->fault==OLD_PENDING) s.buf_status=4;
    if (f->fault==OLD_QUEUE) s.flags &= ~WD_Q_EMPTY;
    if (f->req) {
        ++f->held_polls;
        if (!f->retired && f->held_polls>=2 && f->fault!=NO_DONE && f->fault!=CLOCK_STUCK) {
            f->done= f->fault==BAD_DONE ? 8u : WD_ABORT_MASK;
            s.abort_done=f->done;
        }
        if (f->fault==TIME_CROSSED) s.us += WD_HELD_BUDGET_US;
        if (f->fault==LOST_REQ) s.abort_req=0;
        if (f->fault==HW_COMPLETE) {
            s.buf_status=4;
            s.bank_ctrl &= ~WD_BUFF_AVAIL;
        }
        if (f->fault==RAW_SETUP) { s.flags &= ~WD_BUS_QUIET; s.intr=0x10000; }
        if (f->fault==RAW_RESET) { s.flags &= ~WD_BUS_QUIET; s.sie_status=0x80000; }
        if (f->fault==SYS_DRIFT) s.flags &= ~WD_CLOCK_OK;
        if (f->fault==BAD_READBACK && f->writes) s.bank_ctrl=WD_BUFF_AVAIL;
        if (f->fault==CLASS_DRIFT && !f->busy) s.setup+=1;
        if (f->fault==CLASS_LATE && !f->busy) s.us += WD_HELD_BUDGET_US;
    }
    return s;
}

static bool data(void *ctx, uint8_t bytes[WD_BYTES])
{
    struct fixture *f=ctx;
    if (!f->dcd) return false;
    ++f->data_reads;
    memcpy(bytes,f->bytes,WD_BYTES);
    if (f->fault==CHANGED_PAYLOAD && f->data_reads==2) bytes[95]^=1;
    return true;
}
static void request(void *ctx)
{
    struct fixture *f=ctx;
    ++f->abort_calls;
    f->req=WD_ABORT_MASK;
}

static bool clear_held(void *ctx, uint32_t ep, uint32_t bank)
{
    struct fixture *f=ctx;
    if (f->req!=WD_ABORT_MASK || f->done!=WD_ABORT_MASK || f->ep!=ep ||
        f->bank!=bank || !f->dcd) return false;
    ++f->writes;
    f->bank=f->d.fake_hw.ctrl=0;
    f->d.fake_hw.flags=0;
    f->ep &= ~WD_EP_ENABLE;
    f->dcd=false;
    f->retired=true;
    return true;
}
static bool release_held(void *ctx)
{
    struct fixture *f=ctx;
    ++f->release_calls;
    if (f->fault==RELEASE_FAILED || f->busy || !f->retired) return false;
    if (f->fault!=RELEASE_STILL_SET) f->req=f->done=0;
    return true;
}
static bool owner(void *ctx, struct wd_owner o)
{
    struct fixture *f=ctx;
    return !(f->fault==STALE_TICKET && f->req) && p1_withdraw_owner(&f->d,o);
}

static struct wd_io io_for(struct fixture *f)
{
    return (struct wd_io){f,sample,data,request,clear_held,release_held,owner};
}

static bool open_stream(struct fixture *f)
{
    mm_pcm1 *d=&f->d;
    CHECK(p1_set_begin(d,1,1,1,0)==P1_REQ_CLASS);
    d->fake_hw.flags=1; d->fake_hw.iso=true;
    CHECK(p1_preload(d,f->bytes) && p1_submit_allowed(d,96,96,false));
    /* Bank-zero flags plus exact 96-byte ownership. */
    f->bank=d->fake_hw.ctrl=WD_BUFF_AVAIL|WD_BUFF_FULL|WD_BYTES|0x7000u;
    f->ep=UINT32_C(0xa4000180);
    f->dcd=f->busy=true;
    f->retired=false;
    const uint16_t first=(uint16_t)(f->bytes[0] | ((uint16_t)f->bytes[1]<<8));
    p1_arm(d,f->bank,1,first);
    p1_set_done(d,true);
    CHECK(!d->words[P1_W_FAULT] && d->live.ticket);
    return true;
}

static bool init(struct fixture *f)
{
    memset(f,0,sizeof(*f));
    CHECK(mm_pcm1_init(&f->d));
    f->d.fake_us=100;
    p1_reset(&f->d);
    p1_mount(&f->d,true);
    return open_stream(f);
}

static struct wd_owner old(struct fixture *f)
{
    mm_pcm1 *d=&f->d;
    return (struct wd_owner){d->live.ticket,d->live.epoch,d->live.packet,d->setup_seq,
                             d->words[P1_W_RESET],d->words[P1_W_MOUNT]};
}

static bool scenario(enum injection v)
{
    struct fixture f;
    CHECK(init(&f));
    f.fault=v;
    mm_pcm1 *d=&f.d;
    struct wd_record *r=&d->withdrawal;
    struct wd_io io=io_for(&f);
    if (v==CHIP_B1) { r->chip_id=UINT32_C(0x10002927); r->revision=1; }
    if (v==SLOW_CLOCK) r->sys_khz=48000;
    if (v==STALE_ABORT) f.req=WD_ABORT_MASK;
    if (v==STALE_DONE) f.done=WD_ABORT_MASK;
    if (v==OLD_REF) d->irq=d->live;
    if (v==UNTOUCHED_P1) d->live.packet=1;
    d->setup_seq=d->stop_setup_seq=8;
    CHECK(p1_set_begin(d,1,0,1,0)==P1_REQ_CLASS && d->words[P1_W_ALT]==0);
    struct wd_owner o=old(&f);
    if (v==WRONG_OLD) ++o.ticket;
    bool held=wd_begin(r,&io,o);
    if (v>=CHIP_B1 && v<=BAD_READBACK) {
        CHECK(!held && r->phase==WD_BLOCKED && r->fault!=WD_OK &&
              !f.release_calls && !r->verified_withdrawals);
        CHECK(f.writes==(v==BAD_READBACK ? 1u : 0u));
        CHECK(!d->words[P1_W_N_CANCEL] && !d->words[P1_W_N_HW] && !d->words[P1_W_N_SW]);
        const uint32_t calls=f.abort_calls;
        CHECK(!wd_begin(r,&io,o) && f.abort_calls==calls);
        if (v==NO_DONE || v==CLOCK_STUCK) CHECK(r->fault==WD_TIMEOUT && r->polls==WD_MAX_POLLS);
        if (v==TIME_CROSSED) CHECK(r->fault==WD_TIMEOUT && r->polls==1u);
        CHECK(p1_set_begin(d,1,1,1,0)==P1_REQ_STALL);
        return true;
    }
    CHECK(held && r->phase==WD_BUFFER_CLEARED && f.abort_calls==1 && f.writes==1 &&
          f.req==WD_ABORT_MASK && f.done==WD_ABORT_MASK && !f.release_calls &&
          r->verified_withdrawals==0 && !d->words[P1_W_N_CANCEL] &&
          !d->words[P1_W_N_HW] && !d->words[P1_W_N_SW]);
    if (v!=RETIRE_BUSY) f.busy=false; /* verified class/USBD closure supplied by native hooks */
    const bool released=wd_class_closed(r,&io);
    if (v>=RETIRE_BUSY) {
        CHECK(!released && r->phase==WD_BLOCKED && r->fault != WD_OK &&
              !p1_commit_withdraw(d) && !d->words[P1_W_N_CANCEL]);
        CHECK(!wd_begin(r,&io,o) && f.abort_calls==1 && f.writes==1);
        return true;
    }
    CHECK(released && f.release_calls==1 && !f.req && !f.done && f.retired &&
          r->phase==WD_RELEASED && r->verified_withdrawals==1 && r->requested_ord==1 &&
          r->held_ord==2 && r->cleared_ord==3 && r->class_ord==4 && r->released_ord==5);
    CHECK(p1_commit_withdraw(d));
    p1_set_done(d,true);
    mm_pcm1_service(d);
    CHECK(!d->words[P1_W_FAULT] && d->words[P1_W_STOP]==P1_CANCELLED &&
          d->words[P1_W_TERMINAL]==o.ticket && d->words[P1_W_N_CANCEL]==1 &&
          !d->words[P1_W_N_HW] && !d->words[P1_W_N_SW] &&
          !d->words[P1_W_TERMINAL_IRQ] && !d->words[P1_W_TERMINAL_SW] && !d->live.ticket);
    CHECK(open_stream(&f));
    CHECK(d->words[P1_W_EPOCH]==2 && d->live.ticket==o.ticket+1u &&
          f.bytes[0]==0 && f.bytes[1]==0x10 && !d->words[P1_W_N_CANCEL]);
    ++d->setup_seq;
    d->stop_setup_seq=d->setup_seq;
    CHECK(p1_set_begin(d,1,0,1,0)==P1_REQ_CLASS && !wd_begin(r,&io,old(&f)));
    CHECK(r->phase==WD_BLOCKED && r->fault==WD_EXHAUSTED &&
          r->verified_withdrawals==1 && f.abort_calls==1 && f.writes==1 && f.release_calls==1);
    return true;
}

static bool natural(void)
{
    struct fixture f;
    CHECK(init(&f));
    mm_pcm1 *d=&f.d;
    CHECK(p1_set_begin(d,1,0,1,0)==P1_REQ_CLASS);
    d->fake_hw.ctrl=96; d->fake_hw.pending=true;
    const uint32_t ticket=p1_irq(d,d->fake_hw);
    d->fake_hw.pending=false;
    p1_queue_result(d,true,true,96,ticket);
    p1_set_done(d,true);
    CHECK(d->words[P1_W_STOP]==P1_PENDING && ticket==1 &&
          !p1_consume_begin(d,true,96,ticket)); /* retire after stop, never prime */
    p1_consume_end(d);
    mm_pcm1_service(d);
    CHECK(d->words[P1_W_STOP]==P1_COMPLETED && d->words[P1_W_TERMINAL]==ticket &&
          !d->words[P1_W_N_CANCEL] && !d->withdrawal.attempts);
    return true;
}

int main(void)
{
    if (!natural() || wd_matches_b2_clock(0x20002927,2,52801,48000) ||
        wd_matches_b2_clock(0x20002927,1,125000,48000) ||
        wd_matches_b2_clock(0x20002927,2,125000,0)) return 1;
    for (enum injection v=CLEAN; v<COUNT; ++v) {
        if (!scenario(v)) { fprintf(stderr,"case=%d\n",(int)v); return 1; }
    }
    puts("PASS: PCM1D one bounded p0 withdrawal, real completion separate, ambiguity blocked (host fake)");
    return 0;
}
