-- Run at configuration time on the host. Only this record reaches the player.
local kit = dofile(arg[1] or "performance/kit.lua")
local id = { kick=0, snare=1, clap=1, hat=2, rim=3, tom=4, bell=5, wood=6, crash=7 }
local result = {}
assert(#kit == 8, "expected eight tunings")
for tuning = 1, 8 do
  assert(#kit[tuning] == 8, "expected eight sounds in each tuning")
  for voice = 1, 8 do
    local role = kit[tuning][voice]
    result[#result+1] = assert(id[role], "unknown role at " .. tuning .. "/" .. voice)
  end
end
print("ROLES " .. table.concat(result))
