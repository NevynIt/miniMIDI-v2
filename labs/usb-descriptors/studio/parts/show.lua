local S,m,d=mm.studio,mm.midi.send,mm.dsp
local roots={50,46,53,48,50,46,45,50}
local tune={0,7,12,3,7,14,12,7}
local scenes={0,1,1,2,2,1,0,0}
local start,_,on=S.clock()
if not on then
  assert(S.send("start"))
  start=S.clock()
end
local previous=start
start=(start+15)//16*16
local last,n,r,t=-1
local function release()
  if n then m(1,128,n,0) n=nil end
end
local function bassOff()
  if r then m(2,128,r-12,0) m(2,128,r+t,0) r=nil end
end
while true do
  local pos,bpm,playing=S.clock()
  local k=pos-start
  if not playing or pos<previous or k>=128 then break end
  previous=pos
  if k>=0 and k~=last then
    release()
    local i=k//16+1
    if k//16~=last//16 then
      bassOff()
      r=roots[i]
      t=r==50 and 3 or 4
      local p=(i-1)//2
      d.patch(1,p)
      d.patch(2,3-p)
      S.send("scene",scenes[i])
      print("Tide",i,bpm)
      m(2,144,r-12,80)
      m(2,144,r+t,59)
    end
    if k%2==0 then
      local j=k//2%8+1
      n=r+12+(j==4 and t or tune[j])
      d.cc(1,74,20+12*j)
      m(1,144,n,j%4==1 and 98 or 72)
    end
    last=k
  end
  mm.sleep(15)
end
release()
bassOff()
print("Tide ended")
