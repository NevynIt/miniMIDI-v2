local p = mm.project
p.instrument("Felt")
p.effect("Room")
p.bind("pan", "Sweep")
p.wire("track0", "guestA")
p.load("switch.sqc")
p.start()
