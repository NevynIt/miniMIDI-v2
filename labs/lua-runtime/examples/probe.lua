-- A brief, disposable diagnostic.
local s = mm.stats()
print("My Lua heap", s.self)
print("All Lua heaps", s.lua)
print("Active voices", s.voices)
print("Audio blocks", s.blocks)
print("DSP VM", mm.dsp.patch())
for k,v in pairs(mm.dsp.parameters()) do print(k, v) end
