-- Glass Tide
local p = mm.project
p.instrument("Glass")
p.effect("Echo")
p.bind("minor", "Harmony")
p.wire("keys2", "direct")
p.load("glass.sqc")
p.start()
