# Inert until the authorized t019_stage or t019_enter procedure is called.
proc t019_confirm_core {name} {
    if {[$name curstate] ne "halted"} {error "$name no longer halted"}
    targets $name
    set r [get_reg -force {pc xPSR}]
    set pc [dict get $r pc]
    set psr [dict get $r xPSR]
    echo "T019_HALTED_THREAD_CHECK $name pc=$pc xPSR=$psr"
    if {$pc != 0xea || $psr != 0xf1000000} {
        error "$name not at the required fresh reset-halted Thumb Thread state"
    }
}

proc t019_stage {} {
    if {[catch {
        if {[target names] ne {rp2040.core0 rp2040.core1}} {error "wrong staging target set"}
        if {[file size bootsel.bin] != 64 || [file exists sram-readback.bin]} {error "wrong input or stale readback"}
        init
        echo "T019_FRESH_RESET_HALT_ONCE (no flash probe)"
        reset halt
        targets
        t019_confirm_core rp2040.core1
        t019_confirm_core rp2040.core0
        load_image bootsel.bin 0x20000000 bin
        dump_image sram-readback.bin 0x20000000 64
        t019_confirm_core rp2040.core1
        t019_confirm_core rp2040.core0
        echo "T019_SRAM_DUMP_DONE both cores still at freshly verified halt; no resume or flash command"
    } why]} {
        echo "T019_STOP_STAGE: $why"
        shutdown error
    }
    shutdown
}

proc t019_enter {} {
    if {[catch {
        if {[target names] ne {rp2040.core0}} {error "core0-only setting not in effect"}
        init
        targets
        t019_confirm_core rp2040.core0
        echo "T019_RESUME_CORE0_ONCE 0x20000000"
        resume 0x20000000
        echo "T019_RESUME_RETURNED; USB ROM identity not yet checked"
    } why]} {
        echo "T019_STOP_ENTRY: $why"
        shutdown error
    }
    shutdown
}
