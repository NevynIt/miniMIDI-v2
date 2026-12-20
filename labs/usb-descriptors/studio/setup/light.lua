-- First Light
local p = mm.project
p.instrument("Band")
p.effect("Echo")
p.bind("pan", "Sweep")
p.wire("keys2", "direct")
p.load("light.sqc")
p.start()
