-- Finite setup. Read the selected state, then leave the voice to the sampler.
local p = mm.project
p.instrument("REED.MMI")
p.effect("EMBER.DVM")
p.cc(74, p.get("heat"))
p.cc(71, p.get("tone"))
p.cc(7, p.get("level"))
