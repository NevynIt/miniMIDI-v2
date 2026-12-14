/* T075 exact candidate binding of T071; stage only, never live without separate release. */
/* T071 T069 derivative of exact T038 v3. Offline preparation; native CLI held. */
/* T038: one PCM1 raw host diagnostic, no firmware loader or reset path.
 * --self-test does not initialize libusb or open any USB device.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <inttypes.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <libusb.h>

enum { AS=1,AC=0,EP=0x81,SLOTS=64,PKT=96,NBYTES=6144,CTRL_MS=2000,
       BURST_MS=2000,REAP_MS=1500,FENCE_US=250000,MAX_FENCE_READ=20,NTAGS=42 };
enum { NEVER=0,PENDING=1,COMPLETED=2,CANCELLED=3,BLOCKED=4,QUIESCENT=5 };
struct clock_request { const char *name; uint8_t setup[8], data[14]; };
#include "t071-frozen.h"

struct snapshot { uint32_t w[64]; };
struct packet { unsigned requested, actual, copied; int status; uint8_t bytes[PKT]; };
struct burst {
    bool submitted, terminal, cancel_requested, unrestored_urb;
    int submit_rc, status, library_actual, packets, event_rc, cancel_rc;
    uint64_t submit_start,submit_end, callback_us, cancel_us, cancel_end, event_end;
    unsigned event_pumps,reap_pumps,callback_count;
    struct packet slot[SLOTS];
};
typedef struct backend Backend;
struct backend {
    void *p;
    bool (*link)(Backend *);
    int (*ctrl)(Backend *, const uint8_t [8], uint8_t *, unsigned);
    int (*set_alt)(Backend *, unsigned);
    void (*burst)(Backend *, unsigned, struct burst *);
};
struct run {
    Backend *be;
    bool synthetic, baseline, alt0, pending, gated;
    bool p,a,r,b,s;
    unsigned tags[NTAGS], ntag, set1_requests, groups, grant_k, g_tags[2], grant_attempts;
    uint32_t reset_seq,mount_seq,event_ordinal;
    uint64_t uptime;
    int final_disp;
    const char *reason;
};
#define W(s,k) ((s)->w[F_##k])
#define ARRAY_LEN(x) (sizeof(x)/sizeof((x)[0]))
static volatile sig_atomic_t stopped;
static void request_stop(int sig) { (void)sig; stopped=1; }
static uint64_t us(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t)) abort();
    return (uint64_t)t.tv_sec*UINT64_C(1000000)+(uint64_t)t.tv_nsec/1000;
}
static const char *jbool(bool b) { return b?"true":"false"; }
static void hex(const uint8_t *b, size_t n) {
    static const char h[]="0123456789abcdef";
    for (size_t i=0;i<n;++i) { putchar(h[b[i]>>4]); putchar(h[b[i]&15]); }
}
static const char *status_name(int s) {
    switch(s) {
    case LIBUSB_TRANSFER_COMPLETED:return "COMPLETED";
    case LIBUSB_TRANSFER_ERROR:return "ERROR";
    case LIBUSB_TRANSFER_TIMED_OUT:return "TIMED_OUT";
    case LIBUSB_TRANSFER_CANCELLED:return "CANCELLED";
    case LIBUSB_TRANSFER_STALL:return "STALL";
    case LIBUSB_TRANSFER_NO_DEVICE:return "NO_DEVICE";
    case LIBUSB_TRANSFER_OVERFLOW:return "OVERFLOW";
    default:return "unknown";
    }
}
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1]<<8)); }
static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}
static void put32(uint8_t *p,uint32_t v) {
    for (unsigned i=0;i<4;i++) p[i]=(uint8_t)(v>>(i*8));
}
static uint16_t sample(unsigned epoch,unsigned p,unsigned i) {
    return (uint16_t)(((epoch&1)<<15) | ((epoch>>1)<<12) | ((p*48+i)&0xfff));
}
static bool emitted(void) { return fflush(stdout)==0 && !ferror(stdout); }
static bool gate(struct run *r,bool ok,const char *label) {
    printf("{\"kind\":\"guard\",\"us\":%"PRIu64",\"label\":\"%s\",\"ok\":%s}\n",us(),label,jbool(ok));
    if (!ok && !r->reason) r->reason=label;
    if (!emitted()) {
        if (!r->reason) r->reason="receipt-output-failed";
        return false;
    }
    return ok;
}
static bool usable(struct run *r) {
    return !stopped && !r->pending && !ferror(stdout) && r->be->link(r->be);
}
static int control(struct run *r, const char *label, const uint8_t setup[8],
                   uint8_t *out, unsigned requested_ms) {
    if (!usable(r)) {
        gate(r,false,"control-not-attempted-no-stable-custody");
        return LIBUSB_ERROR_NO_DEVICE;
    }
    uint64_t s=us();
    int rc=r->be->ctrl(r->be,setup,out,requested_ms);
    uint64_t end=us();
    unsigned bound=le16(setup+6);
    printf("{\"kind\":\"control\",\"handleId\":1,\"via\":\"control-in\",\"label\":\"%s\",\"startUs\":%"PRIu64
           ",\"endUs\":%"PRIu64",\"timeoutMs\":%u,\"setupHex\":\"",label,s,end,requested_ms);
    hex(setup,8);
    printf("\",\"rc\":%d,\"requestedLength\":%u,\"actualLength\":",rc,bound);
    if (rc>=0) printf("%d",rc); else fputs("null",stdout);
    fputs(",\"dataHex\":\"",stdout);
    hex(out,rc>=0&&((unsigned)rc)<bound?(unsigned)rc:rc>=0?bound:0);
    puts("\"}"); if (!emitted()) return LIBUSB_ERROR_IO;
    return rc;
}
static bool ctrl_match(struct run *r,const char *label,const uint8_t setup[8],
                       const uint8_t *want,size_t n) {
    uint8_t b[256]={0};
    uint16_t requested=le16(setup+6);
    return gate(r,requested<=sizeof(b)&&n<=requested&&
                control(r,label,setup,b,CTRL_MS)==(int)n && !memcmp(b,want,n),label);
}
static bool get_alt(struct run *r,unsigned want,unsigned tms,const char *label) {
    static const uint8_t get[]={0x81,0x0a,0,0,1,0,1,0};
    uint8_t b[1]={0xff};
    int rc=control(r,label,get,b,tms);
    r->alt0=rc==1 && b[0]==0;
    return gate(r,rc==1 && b[0]==want,label);
}
/* Dedicated sole stop. SET1 is reached only from the grant pair. */
static bool choose_alt(struct run *r,unsigned alt,bool positive_gate,const char *label) {
    if (!gate(r,alt==0&&usable(r)&&positive_gate,"SET_INTERFACE-authorization-and-host-ownership"))
        return false;
    uint8_t setup[8]={0x01,0x0b,(uint8_t)alt,0,1,0,0,0};
    r->alt0=false; /* until independently read back */
    uint64_t s=us();
    int rc=r->be->set_alt(r->be,alt);
    uint64_t end=us();
    printf("{\"kind\":\"control\",\"handleId\":1,\"via\":\"libusb_set_interface_alt_setting\",\"label\":\"%s\",\"startUs\":%"PRIu64
           ",\"endUs\":%"PRIu64",\"interface\":1,\"alt\":%u,\"setupHex\":\"",label,s,end,alt);
    hex(setup,sizeof(setup));
    printf("\",\"setupRepresents\":\"host API arguments only, not a bus trace\",\"rc\":%d,\"actualLength\":0,\"dataHex\":\"\"}\n",rc);
    return gate(r,rc==0&&!stopped,label);
}
static unsigned left_ms(uint64_t deadline) {
    uint64_t n=us();
    if (n>=deadline) return 0;
    uint64_t ms=(deadline-n+999)/1000;
    return ms<CTRL_MS?(unsigned)ms:CTRL_MS;
}
static bool read_snap(struct run *r,const char *label,struct snapshot *s,uint64_t deadline) {
    unsigned ms=left_ms(deadline);
    if (!gate(r,ms>0&&r->ntag<NTAGS,"fresh-snapshot-slot-and-deadline")) return false;
    unsigned j=r->tags[r->ntag++];
    uint8_t setup[8]={0xc0,0x50,(uint8_t)j,(uint8_t)(j>>8),1,0,0,1};
    uint8_t b[256]={0};
    int rc=control(r,label,setup,b,ms);
    if (!gate(r,rc==256&&us()<=deadline&&!memcmp(b,"P1S1",4)&&le32(b+4)==j,label)) return false;
    for (unsigned i=0;i<64;i++) s->w[i]=le32(b+i*4);
    uint64_t now=W(s,uptimeUsLo)+((uint64_t)W(s,uptimeUsHi)<<32);
    if (!r->baseline) {
        r->reset_seq=W(s,busResetSeq);
        r->mount_seq=W(s,mountSeq);
        r->baseline=true;
    }
    if (!gate(r,now>r->uptime&&W(s,busResetSeq)==r->reset_seq&&W(s,mountSeq)==r->mount_seq&&
              W(s,effectiveConfig)==1&&W(s,reserved0)==0&&W(s,reserved1)==0,"snapshot-context")) return false;
    const uint32_t ord=W(s,eventOrdinal);
    if (!gate(r,ord>=r->event_ordinal&&W(s,stopEntryOrd)<=ord&&W(s,fenceOrd)<=ord&&
              W(s,activeStartOrd)<=ord&&W(s,firstArmOrd)<=ord&&W(s,firstIrqOrd)<=ord&&W(s,firstConsumedOrd)<=ord,
              "snapshot-nonregressing-event-order-and-latches-not-in-future")) return false;
    r->uptime=now;
    r->event_ordinal=ord;
    return true;
}
static bool clean(const struct snapshot *s) {
    return W(s,faultBits)==0&&W(s,nAmbiguous)==0&&W(s,lateOldEvents)==0;
}
static bool all_zero(const struct snapshot *s,unsigned lo,unsigned hi) {
    for (unsigned i=lo;i<=hi;i++) if (s->w[i]) return false;
    return true;
}
static bool same(const struct snapshot *s,const struct snapshot *t,unsigned lo,unsigned hi) {
    for (unsigned i=lo;i<=hi;i++) if (s->w[i]!=t->w[i]) return false;
    return true;
}
static bool fence_order(const struct snapshot *s) {
    return W(s,stopEntryOrd)>0&&W(s,stopEntryOrd)<W(s,fenceOrd);
}
static bool zero_fence(const struct snapshot *s) {
    return W(s,fenceOwnedMask)==0&&W(s,fenceBufStatus)==0&&W(s,fenceOldRefs)==0;
}
static bool exact_completed(const struct snapshot *s) {
    uint32_t ticket=W(s,stopEntry_ticket);
    return W(s,lastStopDisposition)==COMPLETED&&ticket>0&&W(s,terminalTicket)==ticket&&
           W(s,terminalIrqTicket)==ticket&&W(s,terminalConsumedTicket)==ticket&&
           W(s,cancelAckTicket)==0&&W(s,nProvenCancel)==0&&fence_order(s)&&zero_fence(s);
}
static bool safe_idle(const struct snapshot *s) {
    if (!clean(s)||W(s,asAlt)!=0||W(s,nQueuedRefs)!=0||W(s,nProvenCancel)!=0||
        !all_zero(s,F_live_ticket,F_live_bufStatus)||!zero_fence(s)||
        W(s,nArm)!=W(s,nHwComplete)||W(s,nArm)!=W(s,nSwConsumed)) return false;
    uint32_t prev=W(s,lastEpoch),disp=W(s,lastStopDisposition);
    if (!prev)
        return disp==NEVER&&W(s,nArm)==0&&W(s,lastStopEpoch)==0;
    if (W(s,lastStopEpoch)!=prev) return false;
    if (disp==COMPLETED) return exact_completed(s);
    return disp==QUIESCENT&&fence_order(s)&&all_zero(s,F_stopEntry_ticket,F_stopEntry_bufStatus)&&
           W(s,stopHwOwnedMask)==0&&W(s,stopRefsAtEntry)==0;
}
static bool first(const struct snapshot *s,unsigned e,bool consumed) {
    uint32_t k=W(s,firstTicket);
    if (!k || W(s,firstEpoch)!=e || W(s,firstP)!=0 || W(s,firstLen)!=96 ||
        W(s,firstSampleBits)!=sample(e,0,0) || !W(s,activeStartOrd) ||
        W(s,activeStartOrd)>=W(s,firstArmOrd)) return false;
    return !consumed || (W(s,firstIrqTicket)==k&&W(s,firstConsumedTicket)==k&&
                        W(s,firstArmOrd)<W(s,firstIrqOrd)&&W(s,firstIrqOrd)<W(s,firstConsumedOrd));
}
static bool active(const struct snapshot *s,unsigned e) {
    return clean(s)&&W(s,asAlt)==1&&W(s,lastEpoch)==e&&W(s,nProvenCancel)==0;
}
static bool owned_bank(const struct snapshot *s,unsigned e,unsigned p) {
    return W(s,live_ticket)>0&&W(s,live_epoch)==e&&W(s,live_p)==p&&W(s,live_bank)==0&&
           W(s,live_len)==96&&W(s,live_bankCtrl16)<=0xffff&&(W(s,live_bankCtrl16)&0x8400)==0x8400&&
           (W(s,live_bankCtrl16)&0x03ff)==96&&W(s,live_epFlags)==1&&W(s,live_bufStatus)==0;
}
static bool arm_pre(const struct snapshot *s,unsigned e) {
    return active(s,e)&&owned_bank(s,e,64)&&W(s,nArm)==65&&W(s,preloadCount)==65&&
           W(s,nHwComplete)==64&&W(s,nSwConsumed)==64&&W(s,nQueuedRefs)==0&&
           W(s,lastIrqTicket)!=0&&W(s,lastIrqTicket)==W(s,lastConsumedTicket)&&
           W(s,live_ticket)>W(s,lastConsumedTicket)&&first(s,e,true);
}
static bool armed_stop(const struct snapshot *pre,const struct snapshot *after,unsigned e) {
    return W(after,stopEntry_ticket)==W(pre,live_ticket)&&W(after,stopEntry_epoch)==e&&
           W(after,stopEntry_p)==64&&W(after,stopEntry_bank)==0&&W(after,stopEntry_len)==96&&
           (W(after,stopEntry_bankCtrl16)&0x8400)==0x8400&&
           (W(after,stopEntry_bankCtrl16)&0x03ff)==96&&
           W(after,stopEntry_epFlags)==1&&W(after,stopEntry_bufStatus)==0&&
           W(after,stopHwOwnedMask)==1&&W(after,stopRefsAtEntry)==0&&W(after,lastStopEpoch)==e&&
           W(after,nArm)==65&&W(after,preloadCount)==65&&
           W(pre,eventOrdinal)<W(after,stopEntryOrd)&&W(after,stopEntryOrd)<=W(after,eventOrdinal)&&
           same(pre,after,F_activeStartOrd,F_firstConsumedOrd);
}
static bool fresh_p0(const struct snapshot *s,unsigned e) {
    return active(s,e)&&first(s,e,false)&&owned_bank(s,e,0)&&
           W(s,live_ticket)==W(s,firstTicket)&&W(s,nArm)==1&&W(s,preloadCount)==1&&
           W(s,nHwComplete)==0&&W(s,nSwConsumed)==0&&W(s,nQueuedRefs)==0&&
           W(s,firstIrqTicket)==0&&W(s,firstConsumedTicket)==0&&W(s,firstIrqOrd)==0&&W(s,firstConsumedOrd)==0;
}
static bool capture_burst(struct run *r,unsigned e) {
    struct burst b={0};
    unsigned id=++r->groups;
    if (!gate(r,usable(r)&&!r->alt0,"finite-burst-host-ownership")) return false;
    r->be->burst(r->be,e,&b);
    r->pending=b.unrestored_urb;
    printf("{\"kind\":\"iso-submit\",\"handleId\":1,\"burstId\":%u,\"epoch\":%u,\"endpoint\":129,\"slots\":%d,"
           "\"slotBytes\":%d,\"requestedBytes\":%d,\"startUs\":%"PRIu64",\"endUs\":%"PRIu64
           ",\"timeoutMs\":%d,\"rc\":%d,\"submitted\":%s}\n",
           id,e,SLOTS,PKT,NBYTES,b.submit_start,b.submit_end,BURST_MS,b.submit_rc,jbool(b.submitted));
    if (b.cancel_requested)
        printf("{\"kind\":\"iso-cancel\",\"handleId\":1,\"burstId\":%u,\"startUs\":%"PRIu64",\"endUs\":%"PRIu64",\"rc\":%d}\n",
               id,b.cancel_us,b.cancel_end,b.cancel_rc);
    printf("{\"kind\":\"iso-terminal\",\"handleId\":1,\"burstId\":%u,\"callbackUs\":%"PRIu64
           ",\"terminal\":%s,\"unreaped\":%s,\"transferStatus\":%d,\"transferStatusName\":\"%s\","
           "\"libraryActualLength\":%d,\"packetDescriptorCount\":%d,\"eventRc\":%d,"
           "\"eventPumpEndUs\":%"PRIu64",\"eventPumpCalls\":%u,\"reapPumpCalls\":%u,\"callbackCount\":%u}\n",
           id,b.callback_us,jbool(b.terminal),jbool(b.unrestored_urb),b.status,status_name(b.status),
           b.library_actual,b.packets,b.event_rc,b.event_end,b.event_pumps,b.reap_pumps,b.callback_count);
    bool ok=b.submitted&&b.submit_rc==0&&b.terminal&&b.callback_count==1&&!b.cancel_requested&&!b.unrestored_urb&&
            b.status==LIBUSB_TRANSFER_COMPLETED&&b.packets==SLOTS&&!b.event_rc&&
            b.callback_us>=b.submit_end&&b.event_end>=b.callback_us&&
            b.callback_us-b.submit_start<=(uint64_t)BURST_MS*1000&&!stopped;
    int limit=b.packets<SLOTS?b.packets:SLOTS;
    if (!b.terminal) limit=0; /* buffer belongs to host stack until callback */
    for (int i=0;i<limit;i++) {
        const struct packet *p=&b.slot[i];
        printf("{\"kind\":\"iso-slot\",\"burstId\":%u,\"slot\":%d,\"offset\":%d,\"requested\":%u,"
               "\"packetStatus\":%d,\"packetStatusName\":\"%s\",\"actualLength\":%u,\"capturedLength\":%u,\"hex\":\"",
               id,i,i*PKT,p->requested,p->status,status_name(p->status),p->actual,p->copied);
        hex(p->bytes,p->copied);
        puts("\"}");
        if (p->requested!=PKT||p->status!=LIBUSB_TRANSFER_COMPLETED||p->actual!=PKT||p->copied!=PKT)
            ok=false;
        else for (unsigned j=0;j<48;j++)
            if (le16(p->bytes+j*2)!=sample(e,(unsigned)i,j)) ok=false;
    }
    return gate(r,ok&&r->be->link(r->be),"finite-64-slot-isoc-payload");
}
static bool stop_once(struct run *r,struct snapshot *s,unsigned e,const char *which,const struct snapshot *pre) {
    uint64_t deadline=us()+FENCE_US;
    if (!choose_alt(r,0,!r->pending,which)) return false;
    unsigned ms=left_ms(deadline);
    if (!gate(r,ms>0,"SET0-within-stop-window")||!get_alt(r,0,ms,"GET_INTERFACE_after_SET0")) return false;
    for (unsigned i=0;i<MAX_FENCE_READ&&left_ms(deadline)>0;i++) {
        if (!read_snap(r,which,s,deadline)||
            !gate(r,W(s,asAlt)==0&&W(s,lastEpoch)==e&&W(s,lastStopEpoch)==e&&clean(s),"stop-context")) return false;
        if (pre) {
            if (!gate(r,armed_stop(pre,s,e),"J3-matching-actual-armed-stop-entry")) return false;
            r->a=true; /* do not erase the actual armed stimulus if retirement remains pending */
        }
        if (W(s,lastStopDisposition)!=PENDING) return true;
        const struct timespec d={0,5000000L};
        nanosleep(&d,NULL);
    }
    return gate(r,false,"stop-decision-incomplete-within-250ms");
}
/* G/P1 words have distinct clocks/counters and independently returned bytes. */
struct guard_snapshot { uint32_t w[32]; };
#define G(s,k) ((s)->w[G_##k])
static uint64_t gu(const struct guard_snapshot *s,unsigned lo) {
    return s->w[lo]|((uint64_t)s->w[lo+1]<<32);
}
static uint64_t pu(const struct snapshot *s) {
    return W(s,uptimeUsLo)|((uint64_t)W(s,uptimeUsHi)<<32);
}
static bool read_g(struct run *r,const char *label,unsigned j,struct guard_snapshot *g) {
    const uint8_t s[8]={0xc0,0x51,(uint8_t)j,(uint8_t)(j>>8),1,2,128,0};
    uint8_t b[128]={0};
    int n=control(r,label,s,b,CTRL_MS);
    if (!gate(r,n==128&&!memcmp(b,"G1S1",4)&&le32(b+4)==j,label)) return false;
    for (unsigned i=0;i<32;i++) g->w[i]=le32(b+4*i);
    return true;
}
static bool g0_clean(const struct guard_snapshot *g,const struct snapshot *j0) {
    const uint32_t s=G(g,currentSetupSeq);
    if (!gu(g,G_cookieLo)||!gu(g,G_nowUsLo)||gu(g,G_nowUsLo)<pu(j0)||!s||s>UINT32_MAX-3||
        !G(g,observerResetEpoch)||!G(g,p1BusResetSeq)||!G(g,p1MountSeq)||G(g,effectiveConfig)!=1||
        G(g,gateState)!=0||G(g,firstFailure)!=0||
        G(g,p1BusResetSeq)!=W(j0,busResetSeq)||G(g,p1MountSeq)!=W(j0,mountSeq)||
        G(g,effectiveConfig)!=W(j0,effectiveConfig)) return false;
    for (unsigned i=G_runK;i<=G_unsafeHistory;i++) if (g->w[i]) return false;
    return true;
}
static bool g1_spent(const struct guard_snapshot *g0,const struct guard_snapshot *g1,unsigned k) {
    const uint32_t s=G(g0,currentSetupSeq);
    uint64_t setup=gu(g1,G_setupUsLo), terminal=gu(g1,G_terminalUsLo), consume=gu(g1,G_consumeUsLo);
    return gu(g1,G_cookieLo)==gu(g0,G_cookieLo)&&G(g1,currentSetupSeq)==s+3&&
           G(g1,observerResetEpoch)==G(g0,observerResetEpoch)&&G(g1,p1BusResetSeq)==G(g0,p1BusResetSeq)&&
           G(g1,p1MountSeq)==G(g0,p1MountSeq)&&G(g1,effectiveConfig)==1&&
           G(g1,gateState)==3&&!G(g1,firstFailure)&&!G(g1,unsafeHistory)&&
           G(g1,preGrantDenied)==G(g0,preGrantDenied)&&G(g1,runK)==k&&
           G(g1,grantSetupSeq)==s+1&&G(g1,terminalTicket)==s+1&&G(g1,consumeSetupSeq)==s+2&&
           G(g1,grantOrd)==1&&G(g1,consumeOrd)==2&&G(g1,matchedFlags)==0x3f&&
           !G(g1,p1ArmsAtTerminal)&&!G(g1,p1ArmsAtConsume)&&G(g1,p1StartOrd)&&G(g1,p1FirstTicket)&&
           setup>0&&setup>=gu(g0,G_nowUsLo)&&setup<=terminal&&terminal<=consume&&consume<=gu(g1,G_nowUsLo)&&
           terminal-setup<250000&&consume-setup<250000;
}
static bool j0_pristine(const struct snapshot *j) {
    return safe_idle(j)&&!W(j,lastEpoch)&&!W(j,preloadCount)&&
           all_zero(j,F_stopEntry_ticket,F_lateOldEvents)&&
           all_zero(j,F_activeStartOrd,F_stopRefsAtEntry)&&!W(j,lastIrqTicket)&&!W(j,lastConsumedTicket);
}
/* All readiness and output checks precede grant. The direct calls below
 * have no intervening I/O, printf/flush, GET or passive USB inventory. */
static bool grant_and_one_set1(struct run *r) {
    const uint8_t grant[8]={0x40,0x5e,(uint8_t)r->grant_k,(uint8_t)(r->grant_k>>8),1,2,0,0};
    const uint8_t set1[8]={0x01,0x0b,1,0,1,0,0,0};
    if (!gate(r,usable(r)&&r->alt0&&r->grant_k&&!r->grant_attempts&&!r->set1_requests,
              "precommit-one-grant-and-immediate-SET1")) return false;
    if (stopped) return false;
    r->grant_attempts++;
    uint64_t s=us();
    int rc=r->be->ctrl(r->be,grant,NULL,250);
    uint64_t e=us(), a=0, b=0;
    int sr=LIBUSB_ERROR_INTERRUPTED;
    bool attempted=rc==0&&!stopped;
    if (attempted) {
        r->set1_requests++; r->alt0=false;
        a=us(); sr=r->be->set_alt(r->be,1); b=us();
    }
    printf("{\"kind\":\"control\",\"via\":\"libusb_control_transfer\",\"label\":\"GRANT\","
           "\"handleId\":1,\"startUs\":%"PRIu64",\"endUs\":%"PRIu64",\"timeoutMs\":250,"
           "\"setupHex\":\"",s,e);
    hex(grant,sizeof(grant));
    printf("\",\"requestedLength\":0,\"nullData\":true,\"rc\":%d,\"actualLength\":",rc);
    if (rc>=0) printf("%d",rc); else fputs("null",stdout);
    puts(",\"dataHex\":\"\"}");
    if (attempted) {
        printf("{\"kind\":\"control\",\"via\":\"libusb_set_interface_alt_setting\","
               "\"label\":\"SET_INTERFACE_1_initial\",\"handleId\":1,\"startUs\":%"PRIu64
               ",\"endUs\":%"PRIu64",\"interface\":1,\"alt\":1,\"setupHex\":\"",a,b);
        hex(set1,sizeof(set1));
        printf("\",\"setupRepresents\":\"host API arguments only, not a bus trace\","
               "\"rc\":%d,\"actualLength\":0,\"dataHex\":\"\"}\n",sr);
    }
    if (!gate(r,rc==0,"GRANT-host-rc0-zero-data")) return false;
    return gate(r,attempted&&sr==0&&!stopped,"SET1-one-shot-host-success");
}

static bool run_sequence(struct run *r) {
    static const uint8_t cfg[]={0x80,8,0,0,0,0,1,0}, one[]={1};
    struct snapshot j0,j1,j2,j3;
    struct guard_snapshot g0,g1;
    if (!ctrl_match(r,"GET_CONFIGURATION",cfg,one,sizeof(one))) return false;
    for (size_t i=0;i<ARRAY_LEN(p1_clocks);i++)
        if (!ctrl_match(r,p1_clocks[i].name,p1_clocks[i].setup,p1_clocks[i].data,
                        le16(p1_clocks[i].setup+6))) return false;
    if (!get_alt(r,0,CTRL_MS,"GET_INTERFACE_initial")||
        !read_snap(r,"J0",&j0,us()+CTRL_MS*1000u)||
        !gate(r,j0_pristine(&j0),"J0-pristine-e0-alt0-no-ownership")||
        !read_g(r,"G0",r->g_tags[0],&g0)||
        !gate(r,g0_clean(&g0,&j0),"G0-closed-pristine-bound-J0")||
        !grant_and_one_set1(r)||
        !read_g(r,"G1",r->g_tags[1],&g1)||
        !gate(r,g1_spent(&g0,&g1,r->grant_k),"G1-exact-terminal-spend-order-and-context")||
        !get_alt(r,1,CTRL_MS,"GET_INTERFACE_first_active")||
        !read_snap(r,"J1",&j1,us()+CTRL_MS*1000u)||
        !gate(r,fresh_p0(&j1,1)&&G(&g1,p1StartOrd)==W(&j1,activeStartOrd)&&
                G(&g1,p1FirstTicket)==W(&j1,firstTicket)&&G(&g1,p1BusResetSeq)==W(&j1,busResetSeq)&&
                G(&g1,p1MountSeq)==W(&j1,mountSeq)&&G(&g1,effectiveConfig)==W(&j1,effectiveConfig)&&
                gu(&g1,G_nowUsLo)<=pu(&j1),"J1-G1-joined-live-e1-p0")) return false;
    r->gated=true;
    if (!capture_burst(r,1)) return false;
    r->p=true; /* independent of any later A/R/B */
    uint64_t deadline=us()+FENCE_US;
    bool armed=false;
    for (unsigned i=0;i<MAX_FENCE_READ&&left_ms(deadline)>0;i++) {
        if (!read_snap(r,"J2",&j2,deadline)||!gate(r,active(&j2,1)&&W(&j2,nArm)<=65,
                                                   "J2-active-no-excess-arming")) return false;
        if (arm_pre(&j2,1)) { armed=true; break; }
        const struct timespec d={0,5000000L};
        nanosleep(&d,NULL);
    }
    if (!gate(r,armed&&!r->pending,"J2-reaped-host-URB-and-observed-live-p64")) return false;
    if (!stop_once(r,&j3,1,"J3",&j2)) return false;
    r->final_disp=(int)W(&j3,lastStopDisposition);
    if (W(&j3,lastStopDisposition)==BLOCKED) {
        r->b=gate(r,fence_order(&j3)&&W(&j3,fenceOwnedMask)==1&&owned_bank(&j3,1,64)&&
                  W(&j3,live_ticket)==W(&j3,stopEntry_ticket)&&
                  W(&j3,nProvenCancel)==0&&W(&j3,cancelAckTicket)==0,
                  "B-retire-blocked-with-unresolved-old-ownership");
        return r->b;
    }
    r->r=gate(r,exact_completed(&j3)&&safe_idle(&j3)&&W(&j3,nHwComplete)==65&&
              W(&j3,nSwConsumed)==65,"R-exact-old-COMPLETED-and-zero-fence-no-restart");
    return r->r;
}

/* Native backend. No device action is reachable from --self-test. */
#define YD "/sys/bus/usb/devices/3-1"
#define ZERO "/sys/bus/usb/devices/3-2"
#define EXACT_BUILD "T075-022524f2ba6c"
#define EXACT_UF2 "85d1f2a994702d7236d372734176017aec6e10e3f0c3e5b84b9e90452ab73a63"
#define EXACT_MANIFEST "d55af386e2a8b6a734535b573ca44fa60320c10d154f9988ea6abbbc4e11df91"
static const char *const passive_names[]={"busnum","devnum","bConfigurationValue","dev",
    "idVendor","idProduct","bcdDevice","serial","product","speed"};
struct passive {
    char path[4096],node_path[64],value[ARRAY_LEN(passive_names)][192];
    struct stat root,node;
    bool got[ARRAY_LEN(passive_names)],root_ok,node_ok,complete;
    uint64_t start,end;
};
struct native {
    libusb_context *ctx;
    libusb_device_handle *h;
    unsigned address;
    uintmax_t want_sd,want_si,want_nd,want_ni;
    char node[64], ydpath[4096], zeropath[4096];
    struct stat root,zero,devnode;
    struct passive baseline[2];
    bool baseline_captured;
    unsigned zero_address;
    int initial_driver[2];
    bool claimed[2], retained_inflight;
};
static bool read_value(const char *dir,const char *name,char *b,size_t size) {
    char p[256];
    if (snprintf(p,sizeof(p),"%s/%s",dir,name)>=(int)sizeof(p)) return false;
    FILE *f=fopen(p,"r");
    if (!f) return false;
    const bool ok=fgets(b,(int)size,f)!=NULL;
    const int rc=fclose(f);
    if (!ok||rc) return false;
    size_t n=strlen(b);
    if (n&&b[n-1]=='\n') b[n-1]='\0';
    return true;
}
static bool val_eq(const char *d,const char *f,const char *s) {
    char b[192]; return read_value(d,f,b,sizeof(b))&&!strcmp(b,s);
}
static bool numeric(const char *s,unsigned max,unsigned *out) {
    if (!*s) return false;
    unsigned a=0;
    for (;*s;s++) {
        if (*s<'0'||*s>'9'||a>max/10) return false;
        a=a*10+(unsigned)(*s-'0');
        if (a>max) return false;
    }
    *out=a;
    return a>0;
}
static bool val_num(const char *d,const char *f,unsigned *n) {
    char b[32]; return read_value(d,f,b,sizeof(b))&&numeric(b,127,n);
}
/* A filesystem projection receipt, never an EP0 transaction or kernel
 * REMOVE/ADD witness. Empty/missing/raced values stay visible as a gap. */
static bool stat_id(const struct stat *a,const struct stat *b) {
    return a->st_dev==b->st_dev&&a->st_ino==b->st_ino&&a->st_rdev==b->st_rdev;
}
static bool passive_read(const char *port,struct passive *p) {
    struct stat root2={0},node2={0};
    char again[4096], expect[40];
    unsigned bus=0, addr=0;
    memset(p,0,sizeof(*p));
    p->start=us();
    if (realpath(port,p->path))
        p->root_ok=!stat(p->path,&p->root)&&S_ISDIR(p->root.st_mode);
    else p->path[0]='\0'; /* realpath may leave a partial implementation-defined path. */
    bool attrs=true;
    for (size_t i=0;i<ARRAY_LEN(passive_names);i++) {
        p->got[i]=read_value(port,passive_names[i],p->value[i],sizeof(p->value[i]));
        attrs=attrs&&p->got[i];
    }
    if (p->got[0]&&p->got[1]&&numeric(p->value[0],127,&bus)&&bus==3&&numeric(p->value[1],127,&addr)) {
        (void)snprintf(p->node_path,sizeof(p->node_path),"/dev/bus/usb/%03u/%03u",bus,addr);
        p->node_ok=!lstat(p->node_path,&p->node)&&S_ISCHR(p->node.st_mode);
    }
    (void)snprintf(expect,sizeof(expect),"%u:%u",major(p->node.st_rdev),minor(p->node.st_rdev));
    p->complete=p->root_ok&&p->node_ok&&attrs&&!strcmp(expect,p->value[3])&&
                realpath(port,again)&&!strcmp(again,p->path)&&!stat(again,&root2)&&stat_id(&root2,&p->root)&&
                !lstat(p->node_path,&node2)&&S_ISCHR(node2.st_mode)&&stat_id(&node2,&p->node);
    for (size_t i=0;i<ARRAY_LEN(passive_names)&&p->complete;i++)
        p->complete=val_eq(port,passive_names[i],p->value[i]);
    p->end=us();
    return p->complete;
}
static bool same_passive(const struct passive *a,const struct passive *b) {
    if (!a->complete||!b->complete||strcmp(a->path,b->path)||strcmp(a->node_path,b->node_path)||
        !stat_id(&a->root,&b->root)||!stat_id(&a->node,&b->node)) return false;
    for (size_t i=0;i<ARRAY_LEN(passive_names);i++)
        if (strcmp(a->value[i],b->value[i])) return false;
    return true;
}
static void passive_emit(const char *phase,const char *port,const struct passive *p) {
    printf("{\"kind\":\"passive-identity\",\"phase\":\"%s\",\"port\":\"%s\","
           "\"startUs\":%"PRIu64",\"endUs\":%"PRIu64",\"complete\":%s,"
           "\"rootReadable\":%s,\"sysfsPathHex\":\"",phase,port,p->start,p->end,jbool(p->complete),jbool(p->root_ok));
    hex((const uint8_t *)p->path,strlen(p->path));
    printf("\",\"rootDev\":%ju,\"rootInode\":%ju,\"nodeReadableChar\":%s,\"node\":\"%s\","
           "\"nodeDev\":%ju,\"nodeInode\":%ju,\"rdevMajor\":%u,\"rdevMinor\":%u,\"attrsHex\":{",
           (uintmax_t)p->root.st_dev,(uintmax_t)p->root.st_ino,jbool(p->node_ok),p->node_path,
           (uintmax_t)p->node.st_dev,(uintmax_t)p->node.st_ino,major(p->node.st_rdev),minor(p->node.st_rdev));
    for (size_t i=0;i<ARRAY_LEN(passive_names);i++) {
        printf("%s\"%s\":",i?",":"",passive_names[i]);
        if (!p->got[i]) fputs("null",stdout);
        else {
            putchar('"');
            hex((const uint8_t *)p->value[i],strlen(p->value[i]));
            putchar('"');
        }
    }
    puts("}}");
}
static bool exact_raw_desc(const char *dir,const uint8_t *d,size_t dn,const uint8_t *c,size_t cn) {
    uint8_t b[256];
    char path[128];
    if (dn+cn>sizeof(b)||snprintf(path,sizeof(path),"%s/descriptors",dir)>=(int)sizeof(path)) return false;
    FILE *f=fopen(path,"rb");
    if (!f) return false;
    size_t n=fread(b,1,sizeof(b),f);
    bool ok=!ferror(f);
    if (fclose(f)) return false;
    return ok&&n==dn+cn&&!memcmp(b,d,dn)&&(!cn||!memcmp(b+dn,c,cn));
}
static bool check_projection(struct native *n,bool initial) {
    struct stat d,z,f,zn;
    unsigned x,y;
    char want[64],yp[4096],zp[4096];
    if (!realpath(YD,yp)||!realpath(ZERO,zp)||stat(yp,&d)||stat(zp,&z)||lstat(n->node,&f)||
        !S_ISDIR(d.st_mode)||!S_ISDIR(z.st_mode)||!S_ISCHR(f.st_mode)||
        !val_eq(YD,"busnum","3")||!val_num(YD,"devnum",&x)||x!=n->address||
        !val_eq(YD,"bConfigurationValue","1")||!val_eq(YD,"idVendor","cafe")||!val_eq(YD,"idProduct","4009")||
        !val_eq(YD,"bcdDevice","0302")||!val_eq(YD,"speed","12")||!val_eq(YD,"serial",p1_strings[3])||!val_eq(YD,"product",p1_strings[2])||
        !val_eq(ZERO,"busnum","3")||!val_num(ZERO,"devnum",&y)||
        !val_eq(ZERO,"idVendor","2e8a")||!val_eq(ZERO,"idProduct","000c")||
        !val_eq(ZERO,"serial","5044466888A8CC1C")||
        !val_eq(ZERO,"product","Debugprobe on Pico (CMSIS-DAP)")||y!=42||
        !exact_raw_desc(YD,p1_dev,sizeof(p1_dev),p1_cfg,sizeof(p1_cfg))||
        !exact_raw_desc(ZERO,zero_desc,sizeof(zero_desc),NULL,0)) return false;
    if (snprintf(want,sizeof(want),"%u:%u",major(f.st_rdev),minor(f.st_rdev))>=(int)sizeof(want)||
        !val_eq(YD,"dev",want)||(uintmax_t)d.st_dev!=n->want_sd||(uintmax_t)d.st_ino!=n->want_si||
        (uintmax_t)f.st_dev!=n->want_nd||(uintmax_t)f.st_ino!=n->want_ni||
        major(f.st_rdev)!=189||minor(f.st_rdev)!=255+n->address||
        z.st_dev!=158||z.st_ino!=458308||lstat("/dev/bus/usb/003/042",&zn)||!S_ISCHR(zn.st_mode)||
        zn.st_dev!=7||zn.st_ino!=2425||major(zn.st_rdev)!=189||minor(zn.st_rdev)!=297||
        !val_eq(ZERO,"dev","189:297")) return false;
    if (initial) {
        n->root=d; n->zero=z; n->devnode=f; n->zero_address=y;
        memcpy(n->ydpath,yp,strlen(yp)+1);
        memcpy(n->zeropath,zp,strlen(zp)+1);
        return true;
    }
    return d.st_dev==n->root.st_dev&&d.st_ino==n->root.st_ino&&
           z.st_dev==n->zero.st_dev&&z.st_ino==n->zero.st_ino&&
           f.st_dev==n->devnode.st_dev&&f.st_ino==n->devnode.st_ino&&f.st_rdev==n->devnode.st_rdev&&
           y==n->zero_address&&!strcmp(yp,n->ydpath)&&!strcmp(zp,n->zeropath);
}
static bool passive_pair(struct native *n,bool initial) {
    struct passive current[2];
    const char *phase=initial?"before-open":"after-sequence-before-cleanup";
    bool y=passive_read(YD,&current[0]), z=passive_read(ZERO,&current[1]);
    passive_emit(phase,"3-1",&current[0]);
    passive_emit(phase,"3-2",&current[1]);
    if (!emitted()) return false;
    if (!n->baseline_captured&&!initial) return false;
    bool matched=y&&z&&stat_id(&n->root,&current[0].root)&&stat_id(&n->zero,&current[1].root)&&
                 stat_id(&n->devnode,&current[0].node)&&!strcmp(n->node,current[0].node_path)&&check_projection(n,false);
    if (!matched) return false;
    if (initial) {
        memcpy(n->baseline,current,sizeof(current));
        n->baseline_captured=true;
        return true;
    }
    return same_passive(&n->baseline[0],&current[0])&&same_passive(&n->baseline[1],&current[1]);
}
static bool native_link(Backend *b) {
    struct native *n=b->p;
    return n->h&&check_projection(n,false);
}
static int native_ctrl(Backend *b,const uint8_t s[8],uint8_t *o,unsigned timeout) {
    struct native *n=b->p;
    return libusb_control_transfer(n->h,s[0],s[1],le16(s+2),le16(s+4),o,le16(s+6),timeout);
}
static int native_set(Backend *b,unsigned alt) {
    struct native *n=b->p;
    return libusb_set_interface_alt_setting(n->h,AS,(int)alt);
}
struct cb { int done; unsigned count; uint64_t stamp; };
static void iso_done(struct libusb_transfer *t) {
    struct cb *c=t->user_data;
    if (!c->count++) c->stamp=us();
    c->done=1;
}
static void native_burst(Backend *be,unsigned epoch,struct burst *b) {
    (void)epoch;
    struct native *n=be->p;
    uint8_t *buf=calloc(NBYTES,1);
    struct cb *c=calloc(1,sizeof(*c));
    struct libusb_transfer *t=libusb_alloc_transfer(SLOTS);
    b->status=-1; b->library_actual=-1;
    b->submit_start=us();
    if (!buf||!c||!t) { b->submit_rc=LIBUSB_ERROR_NO_MEM; b->submit_end=us(); goto cleanup; }
    libusb_fill_iso_transfer(t,n->h,EP,buf,NBYTES,SLOTS,iso_done,c,BURST_MS);
    libusb_set_iso_packet_lengths(t,PKT);
    b->submit_rc=libusb_submit_transfer(t);
    b->submit_end=us();
    if (b->submit_rc) goto cleanup;
    b->submitted=true;
    {
        const uint64_t deadline=b->submit_start+(uint64_t)BURST_MS*1000;
        while (!c->done && !stopped && us()<deadline && native_link(be)) {
            const unsigned ms=left_ms(deadline);
            struct timeval delay={ .tv_sec=0,.tv_usec=(long)(ms>20?20:ms)*1000 };
            b->event_pumps++;
            int rc=libusb_handle_events_timeout_completed(n->ctx,&delay,&c->done);
            if (rc&&rc!=LIBUSB_ERROR_INTERRUPTED) { b->event_rc=rc; break; }
        }
        if (!c->done) {
            b->cancel_requested=true;
            b->cancel_us=us();
            b->cancel_rc=libusb_cancel_transfer(t);
            b->cancel_end=us();
            const uint64_t reap=b->cancel_us+(uint64_t)REAP_MS*1000;
            while (!c->done && us()<reap) {
                unsigned ms=left_ms(reap);
                struct timeval delay={ .tv_sec=0,.tv_usec=(long)(ms>20?20:ms)*1000 };
                b->reap_pumps++;
                int rc=libusb_handle_events_timeout_completed(n->ctx,&delay,&c->done);
                if (rc&&rc!=LIBUSB_ERROR_INTERRUPTED) {
                    if (!b->event_rc) b->event_rc=rc;
                    break;
                }
            }
        }
    }
    b->event_end=us();
    b->callback_count=c->count;
    if (!c->done) {
        /* No descriptor/buffer read, set-alt, close, release or free while owned by libusb.
         * Leave the heap/handle live until process exit, report OS cleanup as unanalyzed.
         */
        b->unrestored_urb=true;
        n->retained_inflight=true;
        return;
    }
    b->terminal=true; b->callback_us=c->stamp;
    b->status=(int)t->status; b->library_actual=t->actual_length; /* not an ISO packet verdict */
    b->packets=t->num_iso_packets;
    for (int i=0;i<t->num_iso_packets && i<SLOTS;i++) {
        const struct libusb_iso_packet_descriptor *p=&t->iso_packet_desc[i];
        struct packet *q=&b->slot[i];
        q->requested=p->length; q->actual=p->actual_length; q->status=(int)p->status;
        q->copied=q->actual>PKT?PKT:q->actual;
        memcpy(q->bytes,buf+(size_t)i*PKT,q->copied);
    }
cleanup:
    if (t) libusb_free_transfer(t);
    free(buf);
    free(c);
}
static void owner(const char *operation,int iface,int rc) {
    printf("{\"kind\":\"owner\",\"us\":%"PRIu64",\"operation\":\"%s\",\"interface\":%d,\"rc\":%d}\n",
           us(),operation,iface,rc);
    (void)emitted();
}
static bool lifetime(const char *operation,uint64_t start,uint64_t end,bool attempted,int rc) {
    printf("{\"kind\":\"handle-lifetime\",\"handleId\":1,\"operation\":\"%s\","
           "\"startUs\":%"PRIu64",\"endUs\":%"PRIu64",\"attempted\":%s,\"rc\":%d}\n",
           operation,start,end,jbool(attempted),rc);
    return emitted();
}
/* A no-driver observation is deliberately required before opening/claiming.
 * A kernel-driver query alone would hide an existing usbfs claimant. */
static bool iface_driver(struct native *n,int i,const char *label,bool want_claimed) {
    char name[64], dir[4096], root[128], f[4096], drv[4096];
    struct stat s;
    snprintf(name,sizeof(name),"3-1:1.%d",i);
    snprintf(root,sizeof(root),"%s/%s",YD,name);
    bool exact=realpath(root,dir)&&strlen(dir)==strlen(n->ydpath)+1+strlen(name)&&
             !strncmp(n->ydpath,dir,strlen(n->ydpath))&&dir[strlen(n->ydpath)]=='/'&&
             !strcmp(dir+strlen(n->ydpath)+1,name)&&val_eq(root,"bInterfaceClass","01")&&
             val_eq(root,"bInterfaceNumber",i==AC?"00":"01")&&
             val_eq(root,"bInterfaceSubClass",i==AC?"01":"02")&&val_eq(root,"bInterfaceProtocol","20");
    bool bound=false, known=false;
    const char *owner_name=NULL;
    if (exact&&snprintf(f,sizeof(f),"%s/driver",root)<(int)sizeof(f)) {
        if (!lstat(f,&s)) {
            bound=true;
            if (S_ISLNK(s.st_mode)&&realpath(f,drv)) {
                const char *base=strrchr(drv,'/');
                if (base&&base[1]) { owner_name=base+1; known=true; }
            }
        } else known=errno==ENOENT; /* interface confirmed before this */
    }
    printf("{\"kind\":\"driver-projection\",\"us\":%"PRIu64",\"label\":\"%s\","
           "\"interface\":%d,\"exact\":%s,\"known\":%s,\"bound\":%s,\"driverNameHex\":\"",
           us(),label,i,jbool(exact),jbool(known),jbool(bound));
    if (owner_name) hex((const uint8_t *)owner_name,strlen(owner_name));
    puts("\"}");
    return emitted()&&exact&&known&&
           (want_claimed ? (bound&&owner_name&&!strcmp(owner_name,"usbfs")) : !bound);
}
static bool native_identity_and_claim(struct native *n,struct run *r) {
    if (!gate(r,check_projection(n,true),"exact-YD-3-1-and-Zero-3-2-projections")) return false;
    printf("{\"kind\":\"identity\",\"us\":%"PRIu64",\"path\":\"3-1\",\"bus\":3,\"address\":%u,"
           "\"sysfs\":\"%s\",\"parentInode\":%ju,\"node\":\"%s\",\"nodeInode\":%ju,"
           "\"rdevMajor\":%u,\"rdevMinor\":%u,\"zeroPath\":\"3-2\",\"zeroAddress\":%u,\"zeroInode\":%ju}\n",
           us(),n->address,n->ydpath,(uintmax_t)n->root.st_ino,n->node,(uintmax_t)n->devnode.st_ino,
           major(n->devnode.st_rdev),minor(n->devnode.st_rdev),n->zero_address,(uintmax_t)n->zero.st_ino);
    if (!emitted()||!gate(r,passive_pair(n,true),"raw-sysfs-usbfs-YD-and-Zero-before-open")) return false;
    bool free_ac=iface_driver(n,AC,"pre-open-AC",false);
    bool free_as=iface_driver(n,AS,"pre-open-AS",false);
    if (!gate(r,free_ac&&free_as,"default-stop-either-bound-or-driver-unknown")) return false;
    int rc=libusb_init(&n->ctx);
    owner("libusb_init",-1,rc);
    if (!gate(r,rc==0&&!stopped,"native-libusb-init")) return false;
    libusb_device **list=NULL;
    ssize_t count=libusb_get_device_list(n->ctx,&list);
    if (!gate(r,count>=0,"native-device-list")) return false;
    libusb_device *chosen=NULL; unsigned candidates=0;
    for (ssize_t i=0;i<count;i++) {
        libusb_device *d=list[i]; uint8_t port[8];
        if (libusb_get_bus_number(d)!=3||libusb_get_device_address(d)!=n->address) continue;
        if (libusb_get_port_numbers(d,port,sizeof(port))!=1||port[0]!=1||libusb_get_device_speed(d)!=LIBUSB_SPEED_FULL)
            continue;
        struct libusb_device_descriptor desc;
        if (libusb_get_device_descriptor(d,&desc)||desc.idVendor!=0xcafe||desc.idProduct!=0x4009||desc.bcdDevice!=0x0302)
            continue;
        chosen=d; candidates++;
    }
    bool ok=gate(r,candidates==1&&check_projection(n,false),"fresh-exact-bus-address-and-FS-3-1-device-selection");
    uint64_t open_start=us();
    rc=ok?libusb_open(chosen,&n->h):LIBUSB_ERROR_NO_DEVICE;
    uint64_t open_end=us();
    bool logged=lifetime("libusb_open",open_start,open_end,ok,rc);
    owner("libusb_open_exact_usbfs_parent",-1,rc);
    libusb_free_device_list(list,1);
    if (!gate(r,logged&&ok&&rc==0,"open-exact-one-handle")) return false;
    static const uint8_t dev[]={0x80,6,0,1,0,0,18,0},cfg[]={0x80,6,0,2,0,0,127,0};
    static const uint8_t lang[]={4,3,9,4}, lreq[]={0x80,6,0,3,0,0,128,0};
    if (!ctrl_match(r,"exact-Device-descriptor",dev,p1_dev,sizeof(p1_dev))||
        !ctrl_match(r,"exact-Configuration-descriptor",cfg,p1_cfg,sizeof(p1_cfg))||
        !ctrl_match(r,"exact-LANGID-0409",lreq,lang,sizeof(lang))) return false;
    for (unsigned i=1;i<ARRAY_LEN(p1_strings);i++) {
        uint8_t s[8]={0x80,6,(uint8_t)i,3,9,4,128,0}, ref[128]={0};
        size_t len=strlen(p1_strings[i]);
        if (!gate(r,2+2*len<=sizeof(ref),"pinned-string-length")) return false;
        ref[0]=(uint8_t)(2+2*len); ref[1]=3;
        for (size_t j=0;j<len;j++) ref[2+2*j]=(uint8_t)p1_strings[i][j];
        const char *names[]={"","manufacturer","product","serial","audio-IAD-string","audio-AS-string"};
        if (!ctrl_match(r,names[i],s,ref,ref[0])) return false;
    }
    for (int i=0;i<2;i++) {
        n->initial_driver[i]=libusb_kernel_driver_active(n->h,i);
        owner("kernel-driver-initial",i,n->initial_driver[i]);
        if (!gate(r,n->initial_driver[i]>=0,"driver-ownership-readable")) return false;
    }
    if (!gate(r,!n->initial_driver[AC]&&!n->initial_driver[AS],
              "no-kernel-owner-either-interface")) return false;
    for (int i=0;i<2;i++) {
        if (!gate(r,usable(r)&&iface_driver(n,i,"immediate-pre-claim",false),
                  "stable-same-handle-before-unbound-claim")) return false;
        rc=libusb_kernel_driver_active(n->h,i);
        owner("kernel-driver-before-claim",i,rc);
        if (!gate(r,rc==0,"driver-state-unbound-immediately-before-claim")) return false;
        rc=libusb_claim_interface(n->h,i);
        if (!rc) n->claimed[i]=true; /* capture actual state even if log/flush fails */
        owner("exclusive-claim",i,rc);
        if (!gate(r,rc==0,"actual-exclusive-interface-claim")) return false;
    }
    bool claimed_ac=iface_driver(n,AC,"after-both-claims-AC",true);
    bool claimed_as=iface_driver(n,AS,"after-both-claims-AS",true);
    return gate(r,claimed_ac&&claimed_as&&usable(r),"same-parent-with-exclusive-AC0-AS1");
}

static void native_finish(struct native *n,struct run *r) {
    if (!n->h) {
        if (n->ctx) libusb_exit(n->ctx);
        return;
    }
    /* Explicit release, auto-detach, and restore are absent from this build.
     * With claims/unreaped state, process exit can release usbfs custody;
     * this is neither a deliberate SET0 nor proof of clean/reaped state. */
    if (n->retained_inflight||r->pending||n->claimed[0]||n->claimed[1]) {
        uint64_t t=us();
        (void)lifetime("held-until-process-exit-no-explicit-release-or-control",t,t,false,-1);
        owner("cleanup-held-no-manual-release-alt-restore-close-or-transfer-free_OS-exit-not-reap-proof",-1,-1);
        return;
    }
    uint64_t t=us();
    libusb_close(n->h);
    (void)lifetime("libusb_close_void_return",t,us(),true,0);
    libusb_exit(n->ctx);
}

/* Fake host and exact raw reply emitter. Never calls libusb init/open. */
enum scenario { SIM_BLOCK, SIM_RETIRED, SIM_G0_DIRTY, SIM_G0_SHORT,SIM_LOSS_AFTER_G0, SIM_GRANT_REJECT,
    SIM_SET1_REJECT, SIM_G1_SHORT, SIM_G1_COOKIE, SIM_G1_EXTRA_SETUP, SIM_G1_EXPIRY,
    SIM_G1_FLAGS, SIM_G1_WRONG_K, SIM_G1_ARMS, SIM_G1_TIME_BACK, SIM_G1_RESET,
    SIM_G1_WRONG_TICKET, SIM_J1_NO_OWNER,SIM_SHORT_SLOT,SIM_BAD_SLOT,SIM_BAD_ENTRY,
    SIM_UNREAPED,SIM_EARLY_PHASE,SIM_SHORT_STATUS,SIM_FALSE_BLOCK,SIM_PENDING,
    SIM_ORD_REGRESS,SIM_STOP_BEFORE_PRE,SIM_STOP_IN_FUTURE };
struct fake {
    enum scenario mode;
    unsigned epoch, alt, stopped_epoch, captured_epoch, set0, set1;
    unsigned grant, g0, g1, last, k, wire_violation;
    uint64_t uptime, g0_time;
};
static bool fake_link(Backend *b) {
    const struct fake *f=b->p;
    return f->mode!=SIM_LOSS_AFTER_G0||f->g0==0;
}
static void fake_snap(struct fake *f,struct snapshot *s,unsigned tag) {
    memset(s,0,sizeof(*s));
    uint32_t *w=s->w;
    const unsigned e=f->epoch, stopped_e=f->stopped_epoch;
    const bool captured=e&&e==f->captured_epoch;
    const bool unresolved=stopped_e&&(f->mode==SIM_BLOCK||f->mode==SIM_FALSE_BLOCK||f->mode==SIM_PENDING);
    w[F_magic4]=UINT32_C(0x31533150);
    w[F_challenge16]=tag;
    f->uptime+=100;
    w[F_uptimeUsLo]=(uint32_t)f->uptime; w[F_uptimeUsHi]=(uint32_t)(f->uptime>>32);
    w[F_busResetSeq]=2; w[F_mountSeq]=1; w[F_effectiveConfig]=1;
    w[F_asAlt]=f->alt; w[F_lastEpoch]=e;
    if (e) {
        const unsigned k=e*100, o=e*256;
        /* Synthetic ordered landmarks: start, first arm, then the
         * 64-packet complete/consume/rearm prefix to pending p64. */
        w[F_eventOrdinal]=o+(captured?193:1);
        w[F_nArm]=w[F_preloadCount]=captured?65:1;
        w[F_nHwComplete]=w[F_nSwConsumed]=captured?64:0;
        w[F_activeStartOrd]=o; w[F_firstArmOrd]=o+1;
        w[F_firstTicket]=k; w[F_firstEpoch]=e; w[F_firstLen]=96;
        w[F_firstSampleBits]=sample(e,0,0);
        if (captured) {
            w[F_firstIrqTicket]=w[F_firstConsumedTicket]=k;
            w[F_firstIrqOrd]=o+2; w[F_firstConsumedOrd]=o+3;
            w[F_lastIrqTicket]=w[F_lastConsumedTicket]=k+63;
        }
        if (f->alt) {
            const unsigned p=captured?64:0;
            w[F_live_ticket]=k+p; w[F_live_epoch]=e; w[F_live_p]=p;
            w[F_live_len]=96; w[F_live_epFlags]=1; w[F_live_bankCtrl16]=0x8460;
        }
    }
    if (stopped_e) {
        const unsigned ticket=100*stopped_e+64;
        w[F_lastStopEpoch]=stopped_e;
        w[F_lastStopDisposition]=unresolved?BLOCKED:COMPLETED;
        w[F_stopEntry_ticket]=ticket;
        if (f->mode==SIM_BAD_ENTRY) w[F_stopEntry_ticket]++;
        w[F_stopEntry_epoch]=stopped_e; w[F_stopEntry_p]=64; w[F_stopEntry_len]=96;
        w[F_stopEntry_epFlags]=1; w[F_stopEntry_bankCtrl16]=0x8460; w[F_stopHwOwnedMask]=1;
        w[F_stopEntryOrd]=stopped_e*256+194;
        w[F_fenceOrd]=w[F_stopEntryOrd]+(unresolved?1:3);
        if (f->mode==SIM_PENDING) { w[F_lastStopDisposition]=PENDING; w[F_fenceOrd]=0; }
        const unsigned observed=w[F_fenceOrd]?w[F_fenceOrd]:w[F_stopEntryOrd];
        if (w[F_eventOrdinal]<observed) w[F_eventOrdinal]=observed;
        if (unresolved) {
            w[F_fenceOwnedMask]=f->mode==SIM_FALSE_BLOCK?0:1;
            if (!f->alt&&w[F_fenceOwnedMask]) {
                w[F_live_ticket]=ticket; w[F_live_epoch]=stopped_e; w[F_live_p]=64;
                w[F_live_len]=96; w[F_live_epFlags]=1; w[F_live_bankCtrl16]=0x8460;
            }
        }
        else {
            w[F_terminalTicket]=w[F_terminalIrqTicket]=w[F_terminalConsumedTicket]=ticket;
            if (e==stopped_e) {
                w[F_nHwComplete]=w[F_nSwConsumed]=65;
                w[F_lastIrqTicket]=w[F_lastConsumedTicket]=ticket;
            }
        }
        }
    if (e==1&&f->alt&&captured&&f->mode==SIM_EARLY_PHASE) w[F_live_bankCtrl16]=0x8060;
    if (e==1&&f->alt&&captured&&f->mode==SIM_ORD_REGRESS) w[F_eventOrdinal]=e*256;
    if (!f->alt&&stopped_e==1&&f->mode==SIM_STOP_BEFORE_PRE)
        w[F_stopEntryOrd]=e*256+193; /* equal to J2, despite otherwise nonregressing snapshot */
    if (!f->alt&&stopped_e==1&&f->mode==SIM_STOP_IN_FUTURE) w[F_stopEntryOrd]=w[F_eventOrdinal]+1;
    if (e==1&&!captured&&f->mode==SIM_J1_NO_OWNER)
        for (unsigned i=F_live_ticket;i<=F_live_bufStatus;i++) w[i]=0;
}
static int fake_ctrl(Backend *b,const uint8_t s[8],uint8_t *o,unsigned timeout) {
    struct fake *f=b->p;
    const unsigned prior=f->last;
    f->last=0;
    if (prior==2) { f->wire_violation++; return LIBUSB_ERROR_PIPE; } /* after GRANT only SET1 */
    if (prior==3&&!(s[0]==0xc0&&s[1]==0x51)) { f->wire_violation++; return LIBUSB_ERROR_PIPE; }
    if (s[0]==0x40&&s[1]==0x5e&&le16(s+4)==513&&le16(s+6)==0&&!o&&timeout==250&&
        le16(s+2)&&prior==1&&!f->grant) {
        f->grant++; f->k=le16(s+2); f->last=2;
        return f->mode==SIM_GRANT_REJECT?LIBUSB_ERROR_PIPE:0;
    }
    if (s[0]==0xc0&&s[1]==0x51&&le16(s+4)==513&&le16(s+6)==128&&le16(s+2)) {
        uint32_t w[32]={0};
        const bool post=prior==3;
        if (!post&&f->g0) { f->wire_violation++; return LIBUSB_ERROR_PIPE; }
        w[G_magicG1S1]=0x31533147;
        w[G_echoJ]=le16(s+2);
        w[G_cookieLo]=0xca50b130;
        w[G_cookieHi]=0x114a3f19;
        f->uptime+=post?300:100;
        w[G_nowUsLo]=(uint32_t)f->uptime;
        w[G_observerResetEpoch]=7; w[G_p1BusResetSeq]=2; w[G_p1MountSeq]=1;
        w[G_effectiveConfig]=1; w[G_preGrantDenied]=4;
        w[G_currentSetupSeq]=post?48:45;
        if (post) {
            f->g1++;
            w[G_gateState]=3; w[G_runK]=f->k; w[G_grantSetupSeq]=46;
            w[G_terminalTicket]=46; w[G_consumeSetupSeq]=47;
            w[G_grantOrd]=1; w[G_consumeOrd]=2;
            w[G_setupUsLo]=(uint32_t)f->g0_time+40;
            w[G_terminalUsLo]=(uint32_t)f->g0_time+120;
            w[G_consumeUsLo]=(uint32_t)f->g0_time+140;
            w[G_p1StartOrd]=256; w[G_p1FirstTicket]=100; w[G_matchedFlags]=0x3f;
            switch(f->mode) {
            case SIM_G1_COOKIE:w[G_cookieHi]++;break;
            case SIM_G1_EXTRA_SETUP:w[G_currentSetupSeq]++;break;
            case SIM_G1_EXPIRY:
                w[G_consumeUsLo]=w[G_setupUsLo]+250000; w[G_nowUsLo]=w[G_consumeUsLo]; break;
            case SIM_G1_FLAGS:w[G_matchedFlags]=0x1f;break;
            case SIM_G1_WRONG_K:w[G_runK]++;break;
            case SIM_G1_ARMS:w[G_p1ArmsAtConsume]=1;break;
            case SIM_G1_TIME_BACK:w[G_terminalUsLo]=w[G_setupUsLo]-1;break;
            case SIM_G1_RESET:w[G_observerResetEpoch]++;break;
            case SIM_G1_WRONG_TICKET:w[G_p1FirstTicket]++;break;
            default:break;
            }
        } else {
            f->g0++; f->last=1; f->g0_time=f->uptime;
            if (f->mode==SIM_G0_DIRTY) w[G_unsafeHistory]=1;
        }
        for (unsigned i=0;i<32;i++) put32(o+4*i,w[i]);
        return ((!post&&f->mode==SIM_G0_SHORT)||(post&&f->mode==SIM_G1_SHORT))?127:128;
    }
    if (s[0]==0x80&&s[1]==8&&le16(s+6)==1) { o[0]=1; return 1; }
    if (s[0]==0x81&&s[1]==0x0a&&le16(s+4)==1&&le16(s+6)==1) { o[0]=(uint8_t)f->alt; return 1; }
    for (size_t i=0;i<ARRAY_LEN(p1_clocks);i++) if (!memcmp(s,p1_clocks[i].setup,8)) {
        uint16_t n=le16(s+6); memcpy(o,p1_clocks[i].data,n); return n;
    }
    if (s[0]==0xc0&&s[1]==0x50&&le16(s+4)==1&&le16(s+6)==256&&le16(s+2)>0) {
        struct snapshot r;
        fake_snap(f,&r,le16(s+2));
        for (unsigned i=0;i<64;i++) put32(o+4*i,r.w[i]);
        return f->mode==SIM_SHORT_STATUS && f->captured_epoch?255:256;
    }
    return LIBUSB_ERROR_PIPE;
}
static int fake_set(Backend *b,unsigned alt) {
    struct fake *f=b->p;
    if (alt==1&&f->last==2&&!f->alt&&!f->set1&&f->grant==1) {
        f->set1++;
        if (f->mode==SIM_SET1_REJECT) return LIBUSB_ERROR_PIPE;
        f->epoch=1; f->last=3;
    } else if (alt==0&&f->alt==1&&!f->set0) {
        f->set0++; f->stopped_epoch=f->epoch;
    } else { f->wire_violation++; return LIBUSB_ERROR_PIPE; }
    f->alt=alt;
    return 0;
}
static void fake_burst(Backend *b,unsigned epoch,struct burst *r) {
    struct fake *f=b->p;
    r->submit_start=us(); r->submit_end=us();
    r->submitted=true;
    if (f->mode==SIM_UNREAPED) {
        r->cancel_requested=true; r->cancel_us=us(); r->cancel_end=us(); r->unrestored_urb=true;
        r->event_end=us(); r->event_pumps=1; r->reap_pumps=1;
        r->status=-1; r->library_actual=-1;
        return;
    }
    r->terminal=true; r->callback_count=1; r->status=LIBUSB_TRANSFER_COMPLETED; r->callback_us=us();
    r->event_end=us(); r->event_pumps=1;
    r->packets=SLOTS; r->library_actual=0; /* deliberately not an ISO receipt */
    for (unsigned i=0;i<SLOTS;i++) {
        struct packet *p=&r->slot[i];
        p->requested=PKT; p->actual=PKT; p->copied=PKT;
        p->status=LIBUSB_TRANSFER_COMPLETED;
        for (unsigned j=0;j<48;j++) {
            uint16_t w=sample(epoch,i,j);
            p->bytes[2*j]=(uint8_t)w; p->bytes[2*j+1]=(uint8_t)(w>>8);
        }
        if (i==31&&f->mode==SIM_SHORT_SLOT) { p->actual--; p->copied--; }
        if (i==20&&f->mode==SIM_BAD_SLOT) p->bytes[7]^=1;
    }
    f->captured_epoch=epoch;
}
static void result(const struct run *r,bool seq,const char *label) {
    printf("{\"kind\":\"verdict\",\"us\":%"PRIu64",\"record\":\"%s\",\"syntheticOnly\":%s,"
           "\"sequenceCompleted\":%s,\"P\":%s,\"A\":%s,\"R\":%s,\"B\":%s,\"S\":%s,"
           "\"gated\":%s,\"grantAttempts\":%u,\"SET1requests\":%u,\"groups\":%u,\"unreaped\":%s,\"lastStopDisposition\":%d,"
           "\"firstFailure\":\"%s\"}\n",us(),label,jbool(r->synthetic),jbool(seq),
           jbool(r->p),jbool(r->a),jbool(r->r),jbool(r->b),jbool(r->s),jbool(r->gated),r->grant_attempts,r->set1_requests,r->groups,
           jbool(r->pending),r->final_disp,r->reason?r->reason:"");
    (void)emitted();
}
static unsigned bits(const struct run *r) {
    return (unsigned)r->p|((unsigned)r->a<<1)|((unsigned)r->r<<2)|((unsigned)r->b<<3)|((unsigned)r->s<<4);
}
static void plan_line(struct run *,const struct native *,char **,const struct libusb_version *);
static int self_test(bool example_only) {
    const struct { enum scenario m; const char *name; bool seq; unsigned truths,grant,set1,set0,burst; } cases[]={
        {SIM_BLOCK,"clean-gated-P-A-B-no-reopen",true,1+2+8,1,1,1,1},
        {SIM_RETIRED,"clean-gated-P-A-R-no-reopen",true,1+2+4,1,1,1,1},
        {SIM_G0_DIRTY,"G0-unsafe-history",false,0,0,0,0,0},
        {SIM_G0_SHORT,"short-G0",false,0,0,0,0,0},
        {SIM_LOSS_AFTER_G0,"custody-lost-after-G0",false,0,0,0,0,0},
        {SIM_GRANT_REJECT,"failed-grant-rc",false,0,1,0,0,0},
        {SIM_SET1_REJECT,"failed-SET1-rc",false,0,1,1,0,0},
        {SIM_G1_SHORT,"short-G1",false,0,1,1,0,0},
        {SIM_G1_COOKIE,"changed-cookie",false,0,1,1,0,0},
        {SIM_G1_EXTRA_SETUP,"extra-setup",false,0,1,1,0,0},
        {SIM_G1_EXPIRY,"consume-exactly-expired",false,0,1,1,0,0},
        {SIM_G1_FLAGS,"rc0-but-incomplete-device-chain",false,0,1,1,0,0},
        {SIM_G1_WRONG_K,"wrong-K",false,0,1,1,0,0},
        {SIM_G1_ARMS,"arm-before-consume",false,0,1,1,0,0},
        {SIM_G1_TIME_BACK,"terminal-before-setup",false,0,1,1,0,0},
        {SIM_G1_RESET,"observer-reset-drift",false,0,1,1,0,0},
        {SIM_G1_WRONG_TICKET,"G1-vs-J1-ticket",false,0,1,1,0,0},
        {SIM_J1_NO_OWNER,"J1-p0-not-owned",false,0,1,1,0,0},
        {SIM_SHORT_SLOT,"short-ISO-slot",false,0,1,1,0,1},
        {SIM_BAD_SLOT,"wrong-ISO-byte",false,0,1,1,0,1},
        {SIM_BAD_ENTRY,"wrong-stop-entry-ticket",false,1,1,1,1,1},
        {SIM_UNREAPED,"unreaped-host-URB",false,0,1,1,0,1},
        {SIM_EARLY_PHASE,"no-armed-bank",false,1,1,1,0,1},
        {SIM_SHORT_STATUS,"short-EP0-status-after-capture",false,1,1,1,0,1},
        {SIM_FALSE_BLOCK,"block-without-unresolved-ownership",false,1+2,1,1,1,1},
        {SIM_PENDING,"armed-stop-observed-no-retirement-decision",false,1+2,1,1,1,1},
        {SIM_ORD_REGRESS,"J2-event-ordinal-regression",false,1,1,1,0,1},
        {SIM_STOP_BEFORE_PRE,"J3-entry-not-after-J2",false,1,1,1,1,1},
        {SIM_STOP_IN_FUTURE,"J3-entry-beyond-current-ordinal",false,1,1,1,1,1}
    };
    for (size_t i=0;i<(example_only?1:ARRAY_LEN(cases));i++) {
        struct fake f={ .mode=cases[i].m, .uptime=1000000 };
        Backend be={&f,fake_link,fake_ctrl,fake_set,fake_burst};
        struct run r={ .be=&be,.synthetic=true,.final_disp=-1,.grant_k=0x9aa1,.g_tags={0xba51,0xba52} };
        for(unsigned j=0;j<NTAGS;j++) r.tags[j]=(unsigned)(i*NTAGS+j+1);
        printf("{\"kind\":\"synthetic-case\",\"label\":\"%s\",\"us\":%"PRIu64"}\n",cases[i].name,us());
        struct native mock={.address=61};
        char hash[]="0000000000000000000000000000000000000000000000000000000000000000";
        char *values[]={NULL,NULL,NULL,"SYNTHETIC-ONLY",hash,hash};
        plan_line(&r,&mock,values,libusb_get_version());
        bool seq=run_sequence(&r);
        result(&r,seq,cases[i].name);
        if (seq!=cases[i].seq||bits(&r)!=cases[i].truths||f.grant!=cases[i].grant||f.set1!=cases[i].set1||
            f.set0!=cases[i].set0||r.groups!=cases[i].burst||f.wire_violation||r.s) {
            fprintf(stderr,"T071 offline case mismatch: %s (%u flags,%u grant,%u alt1,%u alt0,%u bursts)\n",
                    cases[i].name,bits(&r),f.grant,f.set1,f.set0,r.groups);
            return 1;
        }
    }
    return 0;
}
static bool make_tags(unsigned tags[NTAGS+3]) {
    for(unsigned i=0;i<NTAGS+3;) {
        uint16_t v=0;
        ssize_t n=getrandom(&v,sizeof(v),0);
        if (n<0&&errno==EINTR&&!stopped) continue;
        if (n!=(ssize_t)sizeof(v)||stopped) return false;
        bool repeat=v==0;
        for (unsigned j=0;j<i;j++) if (tags[j]==v) repeat=true;
        if (!repeat) tags[i++]=v;
    }
    return true;
}
static bool node_id_arg(const char *x,uintmax_t *v) {
    if (!*x||strspn(x,"0123456789")!=strlen(x)) return false;
    char *end=NULL;
    errno=0;
    *v=strtoumax(x,&end,10);
    return !errno&&end&&!*end&&*v;
}
static bool digest(const char *x) { return strlen(x)==64 && strspn(x,"0123456789abcdef")==64; }
static void plan_line(struct run *r,const struct native *n,char **argv,const struct libusb_version *lv) {
    printf("{\"kind\":\"plan\",\"collectorVersion\":\"T071-T075-v2\",\"us\":%"PRIu64",\"syntheticOnly\":%s,"
           "\"releaseSHA256\":\"%s\",\"oracleSHA256\":\"%s\",\"grantReleaseSHA256\":\"%s\",\"grantOracleSHA256\":\"%s\","
           "\"descriptorSHA256\":\"%s\",\"zeroDescriptorSHA256\":\"%s\","
           "\"build\":\"%s\",\"uf2SHA256\":\"%s\",\"buildManifestSHA256\":\"%s\","
           "\"path\":\"3-1\",\"bus\":3,\"address\":%u,\"vid\":\"cafe\",\"pid\":\"4009\","
           "\"bcdDevice\":\"0302\",\"product\":\"%s\",\"serial\":\"%s\",\"speed\":\"FS\","
           "\"config\":1,\"AC\":0,\"AS\":1,\"endpoint\":129,\"freq\":48000,\"channels\":1,\"format\":\"S16_LE\","
           "\"slots\":%d,\"slotBytes\":%d,\"controlTimeoutMs\":%d,\"burstTimeoutMs\":%d,"
           "\"cancelReapTimeoutMs\":%d,\"fenceWindowUs\":%d,\"maxFenceReads\":%d,"
           "\"grantK\":%u,\"guardTags\":[%u,%u],\"grantTimeoutMs\":250,"
           "\"allowExplicitDetachAndSafeRestore\":false,\"maxStarts\":1,"
           "\"libusb\":\"%u.%u.%u.%u\",\"deviceHex\":\"",
           us(),jbool(r->synthetic),P1_RELEASE_SHA,P1_ORACLE_SHA,G_RELEASE_SHA,G_ORACLE_SHA,G_DESC_SHA,G_ZERO_DESC_SHA,
           argv[3],argv[4],argv[5],n->address,p1_strings[2],p1_strings[3],
           SLOTS,PKT,CTRL_MS,BURST_MS,REAP_MS,FENCE_US,MAX_FENCE_READ,r->grant_k,r->g_tags[0],r->g_tags[1],
           lv->major,lv->minor,lv->micro,lv->nano);
    hex(p1_dev,sizeof(p1_dev));
    printf("\",\"configHex\":\"");hex(p1_cfg,sizeof(p1_cfg));
    printf("\",\"bootReceiptSHA256\":");
    if (r->synthetic) fputs("null",stdout); else printf("\"%s\"",argv[6]);
    printf(",\"tags\":[");
    for (unsigned i=0;i<NTAGS;i++) printf("%s%u",i?",":"",r->tags[i]);
    puts("],\"expectedBurstSHA256\":[\""G_BURST_SHA"\"]}");
    (void)emitted();
}
int main(int argc,char **argv) {
    if (argc==2&&!strcmp(argv[1],"--self-test")) return self_test(false);
    if (argc==2&&!strcmp(argv[1],"--example-model")) return self_test(true);
    if (argc==2&&!strcmp(argv[1],"--abi-check")) {
        const struct libusb_version *v=libusb_get_version();
        printf("libusb %u.%u.%u.%u API 0x%08x (no init/open)\n",v->major,v->minor,v->micro,v->nano,LIBUSB_API_VERSION);
        return (v->major==1&&v->minor==0&&v->micro==26&&v->nano==11724)?0:1;
    }
    struct native n={0};
    if (argc!=11||strcmp(argv[1],"--candidate-once-after-reviewed-boot")||
        !numeric(argv[2],127,&n.address)||n.address==70||
        strcmp(argv[3],EXACT_BUILD)||strcmp(argv[4],EXACT_UF2)||strcmp(argv[5],EXACT_MANIFEST)||
        !digest(argv[6])||!node_id_arg(argv[7],&n.want_sd)||!node_id_arg(argv[8],&n.want_si)||
        !node_id_arg(argv[9],&n.want_nd)||!node_id_arg(argv[10],&n.want_ni)||
        n.want_si==1442717||n.want_ni==2980) {
        fputs("T075 STOP: exact separately reviewed fresh boot binding required\n",stderr);
        return 2;
    }
    if (signal(SIGINT,request_stop)==SIG_ERR||signal(SIGTERM,request_stop)==SIG_ERR) return 2;
    (void)snprintf(n.node,sizeof(n.node),"/dev/bus/usb/003/%03u",n.address);
    Backend b={&n,native_link,native_ctrl,native_set,native_burst};
    struct run r={.be=&b,.final_disp=-1};
    const struct libusb_version *lv=libusb_get_version();
    unsigned tags[NTAGS+3];
    if (!make_tags(tags)||lv->major!=1||lv->minor!=0||lv->micro!=26||lv->nano!=11724) {
        fputs("T071 STOP: cannot precommit tags or unqualified libusb runtime\n",stderr);
        return 2;
    }
    r.grant_k=tags[0]; r.g_tags[0]=tags[1]; r.g_tags[1]=tags[2];
    memcpy(r.tags,tags+3,sizeof(r.tags));
    plan_line(&r,&n,argv,lv);
    bool seq=!ferror(stdout)&&native_identity_and_claim(&n,&r)&&run_sequence(&r);
    const bool final=passive_pair(&n,false);
    seq=gate(&r,final,"final-sysfs-usbfs-YD-and-Zero-same-as-before")&&seq;
    result(&r,seq,"native-acquisition-not-independent-verdict");
    native_finish(&n,&r);
    return seq?0:1;
}
