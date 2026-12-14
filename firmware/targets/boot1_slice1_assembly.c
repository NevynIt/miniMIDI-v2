#include "slice1_assembly.h"

static mm1_send send_note(void *ctx, mm1_handle dst, mm1_note note) {
    mm1_assembly *app = ctx;
    return mm1_device_send(&app->device, dst, note);
}

static bool gate(void *ctx, mm1_addr addr, bool enable) {
    mm1_assembly *app = ctx;
    ++app->gate_calls;
    app->gate_addr = addr;
    app->gate_enable = enable;
    app->gate_result = mm1_router_gate(&app->router, addr, enable);
    return app->gate_result;
}

static bool attach(void *ctx, mm1_handle h) {
    mm1_assembly *app = ctx;
    return mm1_router_attach(&app->router, h);
}

static mm1_flow detach(void *ctx, mm1_handle h) {
    mm1_assembly *app = ctx;
    return mm1_router_detach(&app->router, h);
}

static mm1_flow ingest(void *ctx, mm1_event event) {
    mm1_assembly *app = ctx;
    return mm1_router_ingest(&app->router, event);
}

static mm1_state read_route(void *ctx) {
    mm1_assembly *app = ctx;
    return mm1_session_read(&app->session);
}

static bool start_usb(void *ctx) {
    mm1_assembly *app = ctx;
    ++app->usb_starts;
    /* Observe the boundary for the host fixture; Boot owns the decisions. */
    app->phase_at_start = app->boot.state;
    app->route_at_start = mm1_session_read(&app->session);
    const mm1_device_links links = {app, attach, detach, ingest, read_route};
    return mm1_device_init(&app->device, links);
}

mm1_rule mm1_base_main_rule(void) {
    return (mm1_rule){{MM1_BASE, MM1_MAIN},
                      {MM1_BASE, MM1_MUSIC_RX}, {MM1_BASE, MM1_MUSIC_TX}, 12};
}

mm_boot_state mm1_start(mm1_assembly *app, mm1_rule rule) {
    const mm_boot_usb_profile profile = {
        .router = &app->router, .session = &app->session,
        .sink = {app, send_note}, .rule = rule, .gate = {app, gate},
        .usb_ctx = app, .start_usb = start_usb
    };
    return mm_boot_start_base_usb(&app->boot, &profile);
}

void mm1_tick(mm1_assembly *app) {
    if (app->boot.state != MM_BOOT_READY) return;
    ++app->usb_services;
    mm1_device_service(&app->device);
    ++app->router_retries;
    (void)mm1_router_retry(&app->router);
}
