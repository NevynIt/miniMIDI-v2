local send = mm.midi.send
local function pair(port, a, b, vel)
  local status = vel > 0 and 144 or 128
  send(port,status,a,vel)
  send(port,status,b,vel)
end
for bar, root in ipairs({48,45,41,43,48,45,41,48}) do
  if bar % 2 == 1 then
    local patch = (bar-1)//2
    mm.dsp.patch(1,patch)
    mm.dsp.patch(2,patch)
    mm.sleep(15)
  end
  local third = root == 45 and 3 or 4
  pair(2,root-12,root-5,82)
  for beat, offset in ipairs({third,7,12,7}) do
    local n = root+12+offset
    pair(1,n,n+7,beat == 1 and 99 or 76)
    mm.sleep(177)
    pair(1,n,n+7,0)
    mm.sleep(48)
  end
  pair(2,root-12,root-5,0)
end
print("Duet complete")
