-- NIGHT 8. Resolve inputs against the selected project, then return to the player.
local p = mm.project
p.instrument("set.mmi")
p.effect("Ember")
p.wire("keys2", "direct")
p.load("song.sqc")
p.tempo(125)
-- The transport waits for Play.
