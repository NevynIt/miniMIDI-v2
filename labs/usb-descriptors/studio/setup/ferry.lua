-- Night Ferry
local p = mm.project
p.instrument("Band")
p.effect("Echo")
p.bind("scene", "routes")
p.wire("keys2", "direct")
p.load("ferry.sqc")
p.start()
