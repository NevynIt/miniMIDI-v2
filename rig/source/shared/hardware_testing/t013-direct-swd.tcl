# T013 only: explicit seven-sector erase, exact padded image, no reboot.
# Sourcing is inert. Invoke t013_program only after native SHA and identity guards.
proc t013_check_geometry {info} {
    set n 0
    foreach line [split $info "\n"] {
        if {[regexp {^# *([0-9]+): +0x([0-9A-Fa-f]+) +\(0x([0-9A-Fa-f]+) +([0-9]+)kB\)} [string trim $line] _ sector offset size kib]} {
            scan $sector %d sector_nr
            scan $offset %x offset_nr
            scan $size %x size_nr
            if {$sector_nr != $n || $offset_nr != ($n * 4096) || $size_nr != 4096 || $kib != 4} {
                error "unexpected flash sector geometry: $line"
            }
            incr n
        }
    }
    if {$n != 1024} {
        error "expected 1024 enumerated 4-KiB sectors, got $n"
    }
}

proc t013_program {} {
    if {[catch {
        if {[file size candidate-padded.bin] != 0x6700 || [file exists readback.bin]} {
            error "incorrect image size or stale readback"
        }
        init
        reset halt
        targets rp2040.core1
        wait_halt 5000
        targets rp2040.core0
        wait_halt 5000
        targets
        flash probe 0
        set bank [lindex [flash list] 0]
        echo "T013_BANK $bank"
        if {[dict get $bank name] ne "rp2040.flash" ||
            [dict get $bank driver] ne "rp2040_flash" ||
            [dict get $bank target] ne "rp2040.core0" ||
            [dict get $bank base] != 0x10000000 ||
            [dict get $bank size] != 0x400000} {
            error "unexpected or unprobed physical flash bank 0: $bank"
        }
        set info [capture {flash info 0 sectors}]
        set receipt [open flash-geometry.txt w]
        puts $receipt $info
        close $receipt
        t013_check_geometry $info
        if {[rp2040.core0 curstate] ne "halted" || [rp2040.core1 curstate] ne "halted"} {
            error "both cores must remain halted before erase"
        }
        echo "T013_GUARDS_PASS bank0 4MiB 1024x4KiB; erase sectors 0..6 only"
        flash erase_sector 0 0 6
        flash write_image candidate-padded.bin 0x10000000 bin
        verify_image candidate-padded.bin 0x10000000 bin
        dump_image readback.bin 0x10000000 0x6700
        targets
        echo "T013_WRITE_VERIFY_DUMP_DONE; no reboot requested"
    } why]} {
        echo "T013_STOP: $why"
        shutdown error
    }
    shutdown
}
