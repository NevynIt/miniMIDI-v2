local m,d,s = mm.midi.send,mm.dsp,mm.sleep
local step = 152
for i,r in ipairs{50,46,53,48,50,46,45,50} do
  local p = (i-1)//2
  if i%2==1 then
    print("Tide",p+1,d.patch(1,p),d.patch(2,3-p))
    s(24)
  end
  local t = r==50 and 3 or 4
  m(2,144,r-12,80)
  m(2,144,r+t,59)
  for j,k in ipairs{0,7,12,t,7,14,12,7} do
    local n = r+12+k
    d.cc(1,74,20+12*j)
    m(1,144,n,j%4==1 and 98 or 72)
    s(step-40)
    m(1,128,n,0)
    s(40)
  end
  m(2,128,r-12,0)
  m(2,128,r+t,0)
end
print("Tide ended")
