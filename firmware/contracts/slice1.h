#ifndef MINIMIDI_SLICE1_H
#define MINIMIDI_SLICE1_H
/* O001 slice 1, contract v1. C11, board independent, not a wire ABI. */
#include <stdbool.h>
#include <stdint.h>

enum { MM1_BASE=1, MM1_MAIN=1, MM1_MUSIC_RX=1, MM1_MUSIC_TX=2,
       MM1_FIXTURE_B=3, MM1_FIXTURE_SINK=4, MM1_FIXTURE_ROUTE_B=2 };
typedef struct { uint16_t board, port; } mm1_port;
typedef struct { mm1_port id; uint32_t gen; } mm1_handle;
typedef struct { uint8_t status, key, velocity; } mm1_note; /* normalized 8n/9n */
typedef struct { mm1_handle src; uint64_t rx_us; mm1_note note; } mm1_event;
typedef enum { MM1_ACCEPTED, MM1_FULL, MM1_OFFLINE, MM1_INVALID } mm1_send;
typedef enum { MM1_OK, MM1_IGNORED, MM1_REFUSED, MM1_STALE, MM1_PENDING } mm1_flow;
typedef struct { void *ctx; mm1_send (*send)(void *, mm1_handle, mm1_note); } mm1_sink;

typedef struct { uint16_t node, route; } mm1_addr;
typedef struct { mm1_addr addr; mm1_port src, dst; int8_t semitones; } mm1_rule;
typedef struct { mm1_addr addr; uint32_t intent, expected_rev; bool enable; } mm1_edit;
typedef struct { mm1_addr addr; uint32_t intent, rev; bool enabled; } mm1_state;
typedef enum { MM1_APPLIED, MM1_BAD_ADDR, MM1_BAD_INTENT, MM1_CONFLICT,
               MM1_GATE_REFUSED } mm1_edit_code;
typedef struct { mm1_edit_code code; uint32_t request_intent; mm1_state committed; } mm1_result;
typedef struct { void *ctx; bool (*apply)(void *, mm1_addr, bool); } mm1_gate;

/* Caller statically instantiates owners via module-provided SDK-free storage headers
   mm1_{router,session,device}_instance.h that complete the corresponding struct. */
typedef struct mm1_router mm1_router;
typedef struct mm1_session mm1_session;
typedef struct mm1_device mm1_device;

void mm1_router_init(mm1_router *, mm1_sink);
/* Install/replace compiled mapping; new rule disabled, replacement preserves gate. */
bool mm1_router_define(mm1_router *, mm1_rule);
bool mm1_router_gate(mm1_router *, mm1_addr, bool enabled);
bool mm1_router_attach(mm1_router *, mm1_handle);
mm1_flow mm1_router_detach(mm1_router *, mm1_handle);
mm1_flow mm1_router_ingest(mm1_router *, mm1_event);
mm1_flow mm1_router_retry(mm1_router *); /* at most one pending release attempt */

void mm1_session_init(mm1_session *, mm1_gate);
mm1_result mm1_session_edit(mm1_session *, mm1_edit);
mm1_state mm1_session_read(const mm1_session *);

typedef struct {
    void *ctx;
    bool (*attach)(void *, mm1_handle);
    mm1_flow (*detach)(void *, mm1_handle);
    mm1_flow (*ingest)(void *, mm1_event);
    mm1_state (*read_route)(void *);
} mm1_device_links;
bool mm1_device_init(mm1_device *, mm1_device_links);
void mm1_device_service(mm1_device *);
mm1_send mm1_device_send(mm1_device *, mm1_handle dst, mm1_note);
#endif
