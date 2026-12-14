/* SDK-free conformance fixture; link once with actual Router and Session.
   Caller supplies distinct writable instances. Returns 0 on pass, source line on failure;
   no NDEBUG-sensitive assert(), dynamic allocation, or host USB access. */
#include "slice1.h"
#include <stddef.h>

typedef struct {
    unsigned used, gates;
    bool block_next, reject_gate;
    mm1_handle dst[32];
    mm1_note note[32];
    mm1_send result[32];
    mm1_router *router;
} probe;

static mm1_send capture(void *ctx, mm1_handle h, mm1_note n) {
    probe *p=ctx;
    if (p->used>=32) return MM1_FULL;
    unsigned i=p->used++;
    p->dst[i]=h; p->note[i]=n;
    p->result[i]=p->block_next ? MM1_FULL : MM1_ACCEPTED;
    p->block_next=false;
    return p->result[i];
}
static bool apply(void *ctx, mm1_addr a, bool enable) {
    probe *p=ctx; ++p->gates;
    return !p->reject_gate && mm1_router_gate(p->router,a,enable);
}
static mm1_event ev(mm1_handle h, uint64_t t, uint8_t st, uint8_t k, uint8_t v) {
    mm1_event e={h,t,{st,k,v}}; return e;
}
static bool row(const probe *p,unsigned i,mm1_handle h,mm1_send r,
                uint8_t st,uint8_t k,uint8_t v) {
    return i<p->used && p->dst[i].id.board==h.id.board && p->dst[i].id.port==h.id.port &&
           p->dst[i].gen==h.gen && p->result[i]==r && p->note[i].status==st &&
           p->note[i].key==k && p->note[i].velocity==v;
}
#define CHECK(x) do { if (!(x)) return __LINE__; } while (0)
int mm1_contract_golden(mm1_router *rt,mm1_session *ss) {
    probe p={0}; p.router=rt;
    mm1_sink sink={&p,capture}; mm1_gate gate={&p,apply};
    const mm1_handle a={{MM1_BASE,MM1_MUSIC_RX},1}, b={{MM1_BASE,MM1_FIXTURE_B},1},
                     d={{MM1_BASE,MM1_FIXTURE_SINK},1}, a2={{MM1_BASE,MM1_MUSIC_RX},2};
    const mm1_addr main_route={MM1_BASE,MM1_MAIN}, other={MM1_BASE,MM1_FIXTURE_ROUTE_B};
    mm1_rule ra={main_route,a.id,d.id,12}, rb={other,b.id,d.id,0};
    mm1_edit A={main_route,1,0,true}, B={main_route,2,0,false}, C={main_route,3,1,false};
    mm1_router_init(rt,sink); mm1_session_init(ss,gate);
    CHECK(mm1_router_define(rt,ra) && mm1_router_define(rt,rb));
    CHECK(mm1_router_attach(rt,a) && mm1_router_attach(rt,b) && mm1_router_attach(rt,d));
    CHECK(mm1_router_gate(rt,other,true));
    CHECK(mm1_router_ingest(rt,ev(a,1,0x90,60,81))==MM1_IGNORED && !p.used);
    mm1_result r=mm1_session_edit(ss,A);
    CHECK(r.code==MM1_APPLIED && r.request_intent==1 && r.committed.rev==1 &&
          r.committed.enabled && p.gates==1);
    r=mm1_session_edit(ss,B);
    CHECK(r.code==MM1_CONFLICT && r.request_intent==2 && r.committed.intent==1);
    CHECK(mm1_session_edit(ss,A).code==MM1_APPLIED && p.gates==1);
    p.reject_gate=true;
    CHECK(mm1_session_edit(ss,C).code==MM1_GATE_REFUSED && p.gates==2);
    mm1_state state=mm1_session_read(ss);
    CHECK(state.addr.node==MM1_BASE && state.addr.route==MM1_MAIN && state.rev==1 &&
          state.intent==1 && state.enabled);
    CHECK(mm1_router_ingest(rt,ev(a,2,0x90,60,81))==MM1_OK);
    CHECK(mm1_router_ingest(rt,ev(b,3,0x91,65,56))==MM1_OK);
    ra.semitones=7; CHECK(mm1_router_define(rt,ra));
    p.block_next=true;
    CHECK(mm1_router_ingest(rt,ev(a,4,0x90,62,70))==MM1_REFUSED);
    CHECK(mm1_router_ingest(rt,ev(a,5,0x80,62,33))==MM1_IGNORED);
    p.block_next=true;
    CHECK(mm1_router_detach(rt,a)==MM1_PENDING);
    CHECK(mm1_router_ingest(rt,ev(b,6,0x91,66,50))==MM1_REFUSED);
    CHECK(mm1_router_retry(rt)==MM1_OK);
    CHECK(mm1_router_attach(rt,a2));
    CHECK(mm1_router_ingest(rt,ev(a,7,0x90,60,55))==MM1_STALE);
    CHECK(mm1_router_ingest(rt,ev(a2,8,0x90,60,55))==MM1_OK);
    CHECK(mm1_router_ingest(rt,ev(a2,9,0x80,60,33))==MM1_OK);
    CHECK(mm1_router_ingest(rt,ev(b,10,0x81,65,19))==MM1_OK);
    CHECK(p.used==8);
    CHECK(row(&p,0,d,MM1_ACCEPTED,0x90,72,81));
    CHECK(row(&p,1,d,MM1_ACCEPTED,0x91,65,56));
    CHECK(row(&p,2,d,MM1_FULL,0x90,69,70));
    CHECK(row(&p,3,d,MM1_FULL,0x80,72,0));
    CHECK(row(&p,4,d,MM1_ACCEPTED,0x80,72,0));
    CHECK(row(&p,5,d,MM1_ACCEPTED,0x90,67,55));
    CHECK(row(&p,6,d,MM1_ACCEPTED,0x80,67,33));
    CHECK(row(&p,7,d,MM1_ACCEPTED,0x81,65,19));
    return 0;
}
