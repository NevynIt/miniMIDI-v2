-- Night Train
local p = mm.project
p.instrument("Band")
p.effect("Echo")
p.bind("scene", "patterns")
p.wire("keys2", "direct")
p.load("train.sqc")
p.start()
