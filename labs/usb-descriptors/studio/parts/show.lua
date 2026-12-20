-- Tide
local p = mm.project
p.instrument("Band")
p.effect("Echo")
p.bind("brightness", "colour")
p.wire("keys2", "direct")
p.load("tide.sqc")
p.roots(50, 46, 53, 48, 50, 46, 45, 50)
p.start()
