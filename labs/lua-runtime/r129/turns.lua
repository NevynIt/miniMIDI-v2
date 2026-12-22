-- Finite panel rehearsal, in relative encoder detents. Values are learned
-- from the resulting APC strip, never from the requested edits below.
local turns = {}
local function turn(step, offset, knob, delta)
  assert(step>=0 and step<32 and offset>=0 and offset<6000 and offset%48==0)
  assert(delta>=-64 and delta<=63 and (knob==1 or knob==6))
  turns[#turns+1]={step*6000+offset,knob,delta}
end
-- Light opens late on step 5, borrowing the 2,400-frame hesitation from R125.
local tone = {
  {0,-18},{2,7},{4,11},{5,6,2400},{7,8},{9,-7},{11,-10},
  {13,-9},{16,-4},{18,6},{20,8},{21,7},{23,5},{24,5},{26,-8},{28,-11},{30,-8}
}
local send = {
  {0,-20},{3,6},{4,9},{6,12},{8,10},{10,-4},{12,-8},{15,-9},
  {16,-14},{18,7},{20,13},{22,11},{24,7},{25,-3},{27,-10},{29,-15},{31,-8}
}
for _,e in ipairs(tone) do turn(e[1],e[3] or 0,1,e[2]) end
for _,e in ipairs(send) do turn(e[1],0,6,e[2]) end
turn(7,480,1,-2) -- same bin, last accepted value
turn(7,960,1,0) -- no change
table.sort(turns,function(a,b) return a[1]<b[1] or (a[1]==b[1] and a[2]<b[2]) end)
for _,e in ipairs(turns) do print(("    {%d, %d, %d},"):format(e[1],e[2],e[3])) end
