-- Two bars of Reed. Move the last note from C5 to A4.
local key = {62, 65, 69, 69}
for i = 1, 4 do
  mm.note((i - 1) * 8, key[i], 96)
end
