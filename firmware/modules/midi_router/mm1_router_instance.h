#ifndef MM1_ROUTER_INSTANCE_H
#define MM1_ROUTER_INSTANCE_H

#include "slice1.h"

/* Storage for static assembly allocation only. Callers must not use fields. */
enum {
    MM1_ROUTER_PORT_CAPACITY = 4,
    MM1_ROUTER_RULE_CAPACITY = 2,
    MM1_ROUTER_HOLD_CAPACITY = 4
};

typedef struct {
    uint32_t gen; /* last admitted generation, retained across detach */
    bool live;
} mm1_router_binding;

typedef struct {
    mm1_rule rule;
    bool enabled;
} mm1_router_row;

typedef struct {
    mm1_handle src, dst;
    uint8_t input_key;
    mm1_note off; /* original delivered channel/key; velocity set on release */
    bool pending;
} mm1_router_hold;

struct mm1_router {
    mm1_sink sink;
    mm1_router_binding ports[MM1_ROUTER_PORT_CAPACITY];
    mm1_router_row rows[MM1_ROUTER_RULE_CAPACITY];
    unsigned row_count;
    /* Active holds in admission order, then pending holds in release order. */
    mm1_router_hold holds[MM1_ROUTER_HOLD_CAPACITY];
    unsigned hold_count;
};

#endif
