# Inert until the authorized t017_stage or t017_enter procedure is called.
proc t017_confirm_core {name} {
    if {[$name curstate] ne "halted"} {error "$name no longer halted"}
    targets $name
    set r [get_reg -force {pc xPSR}]
    set pc [dict get $r pc]
    set psr [dict get $r xPSR]
    echo "T017_HALTED_THREAD_CHECK $name pc=$pc xPSR=$psr"
    if {$pc != 0xea || ($psr & 0x01000000) == 0 || ($psr & 0x1ff) != 0} {
        error "$name not at the last observed reset-halted Thumb Thread state"
    }
}

proc t017_stage {} {
    if {[catch {
        if {[target names] ne {rp2040.core0 rp2040.core1}} {error "wrong staging target set"}
        if {[file size bootsel.bin] != 64 || [file exists sram-readback.bin]} {error "wrong input or stale readback"}
        init
        targets
        t017_confirm_core rp2040.core1
        t017_confirm_core rp2040.core0
        load_image bootsel.bin 0x20000000 bin
        dump_image sram-readback.bin 0x20000000 64
        echo "T017_SRAM_DUMP_DONE no resume or flash command"
    } why]} {
        echo "T017_STOP_STAGE: $why"
        shutdown error
    }
    shutdown
}

proc t017_enter {} {
    if {[catch {
        if {[target names] ne {rp2040.core0}} {error "core0-only setting not in effect"}
        init
        targets
        t017_confirm_core rp2040.core0
        echo "T017_RESUME_CORE0_ONCE 0x20000000"
        resume 0x20000000
        echo "T017_RESUME_RETURNED; USB ROM identity not yet checked"
    } why]} {
        echo "T017_STOP_ENTRY: $why"
        shutdown error
    }
    shutdown
}
