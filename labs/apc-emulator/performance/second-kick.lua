-- Example configuration. Give the sound under E4 in the starting kit a
-- kick's role. Its pitch, voice, velocity and recorded MIDI stay unchanged.
local kit = dofile("performance/kit.lua")
kit[4][5] = "kick"
return kit
