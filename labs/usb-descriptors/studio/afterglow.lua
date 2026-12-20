-- Afterglow - R07
local p = mm.project
p.instrument("Orbit")
p.effect("Velvet")
p.bind("triangle", "filter74")
p.bind("triangle", "delay")
p.wire("keys2", "chord")
p.load("afterglow.sqc")
p.start()
