# OpenOCD 0.12.0, T015/T012 only. Sourcing this file never accesses a device.
# Hardware Testing only: call t015_write_verify from fresh, hash-checked bench scratch.
proc t015_check_bank {} {
    set bank [lindex [flash list] 0]
    if {[dict get $bank name] ne "rp2040.flash" ||
        [dict get $bank driver] ne "rp2040_flash" ||
        [dict get $bank target] ne "rp2040.core0" ||
        [dict get $bank base] != 0x10000000 ||
        [dict get $bank size] != 0x400000} {
        error "unexpected or unprobed YD flash bank 0: $bank"
    }
}

proc t015_write_verify {} {
    if {[catch {
        if {[file size mm1_slice1.bin] != 26296 || [file exists t015-readback.bin]} {
            error "incorrect BIN length or stale readback; use fresh scratch"
        }
        init
        reset halt
        targets rp2040.core1
        wait_halt 5000
        targets rp2040.core0
        wait_halt 5000
        targets

        flash probe 0
        flash banks
        t015_check_bank

        flash write_image erase mm1_slice1.bin 0x10000000 bin
        verify_image mm1_slice1.bin 0x10000000 bin
        dump_image t015-readback.bin 0x10000000 26296
        echo "T015 WRITE_VERIFY_READBACK_DONE; still halted; compare readback before separate reboot"
    } why]} {
        echo "T015 STOP: $why"
        shutdown error
    }
    shutdown
}
