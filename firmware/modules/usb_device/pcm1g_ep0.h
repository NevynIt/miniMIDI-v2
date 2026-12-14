#ifndef PCM1G_EP0_H
#define PCM1G_EP0_H

/* Private offline observer vocabulary, never used to authorize an action. */
#include <stdbool.h>
#include <stdint.h>

enum ep0obs_phase {
    E0_IDLE, E0_SETUP, E0_SETUP_QUEUED, E0_STAGE, E0_SUBMIT, E0_PUBLISHED,
    E0_ARMED, E0_IRQ, E0_QUEUED, E0_CONSUME, E0_OBSERVED, E0_FAILED
};
enum ep0obs_fault {
    E0_NONE, E0_DIRTY, E0_CROSSING, E0_ORDER, E0_QUEUE, E0_SHAPE, E0_TIMEOUT, E0_STACK
};
enum ep0obs_event { E0_EV_SETUP, E0_EV_TRANSFER, E0_EV_RESET };
enum { E0_EP0_IN = 0x80, E0_DEADLINE_US = 250000 };
/* Private fixture bytes, not a released host protocol. */
enum { E0_REQ_TYPE = 0x40, E0_REQ = 0x5e, E0_INDEX = 0x0201 };

struct ep0obs {
    enum ep0obs_phase phase;
    enum ep0obs_fault fault;
    uint32_t setup_seq, tag, epoch, pending;
    uint32_t configuration;
    uint16_t key;
    uint64_t started, last;
    bool unsafe_history, matched_context;
};

uint16_t ep0obs_key(const void *setup);
bool ep0obs_exact(const void *setup); /* shape only, never a ticket */
bool ep0obs_matches(const struct ep0obs *s, const void *setup);
void ep0obs_break(struct ep0obs *s, enum ep0obs_fault f);
void ep0obs_edge(struct ep0obs *s, bool setup, bool reset, bool dirty);
uint32_t ep0obs_capture(struct ep0obs *s, const void *setup, uint64_t now);
void ep0obs_enqueued(struct ep0obs *s, enum ep0obs_event kind,
                     bool ok, uint32_t tag, bool shape);
bool ep0obs_dequeued(struct ep0obs *s, enum ep0obs_event kind,
                     uint32_t tag, bool shape);
void ep0obs_stage(struct ep0obs *s, uint32_t tag, bool clean, uint32_t configuration, uint64_t now);
bool ep0obs_begin(struct ep0obs *s, const void *setup, bool clean, uint64_t now);
void ep0obs_publish(struct ep0obs *s, bool valid_bank, bool crossing);
void ep0obs_submitted(struct ep0obs *s, bool stack_ok, bool crossing);
uint32_t ep0obs_irq(struct ep0obs *s, bool valid_terminal, bool crossing, uint64_t now);
void ep0obs_context(struct ep0obs *s, const void *setup);
void ep0obs_finish(struct ep0obs *s, bool stack_ok, bool clean, uint32_t configuration, uint64_t now);
void ep0obs_tick(struct ep0obs *s, uint64_t now);

#endif
