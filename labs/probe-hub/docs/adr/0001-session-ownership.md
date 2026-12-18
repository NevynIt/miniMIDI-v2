# Keep ownership across a silent debug session

Stock CMSIS-DAP packets carry no hub slot or client identity. A breakpoint and a dead host can both produce long silences, so expiring ownership on a timer could redirect a surviving debugger's next write. The CLI supervises stock OpenOCD, and recovery must exclude old work before reassignment even if that means explicitly releasing a stale session.
