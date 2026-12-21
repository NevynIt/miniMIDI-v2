-- Kit instrument definition. One row per tuning, one role per sound.
-- A sound keeps its identity when another kit puts it on a different key.
local kit = {}
for tuning = 1, 8 do
  kit[tuning] = { "kick", "snare", "hat", "rim", "tom", "bell", "wood", "crash" }
end

-- Example for a custom kit with a second kick in place of its first tom
-- kit[1][5] = "kick"
return kit
