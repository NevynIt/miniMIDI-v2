-- Test only. Give the original script every sixteenth, then stop its clock.
local tick=0
local function emit(kind,a,b)
  print(tick,kind,a,b or 0)
end
mm={
 studio={
 clock=function() return tick,109,tick<256 end,
 send=function(k,a,b,c)
   if k=="param" then emit("filter74",b)
   elseif k=="bus" then emit("delay",c)
   else emit(k,a) end
 end},
 sleep=function() tick=tick+1 end,
 midi={send=function(p,s,a,b) assert(p==2) emit(s==145 and "on" or "off",a,b) end},
 dsp={cc=function(p,n,v) assert(p==1 and n==74) emit("cc74",v) end}
}
-- Ignore the original bar announcements.
local original=assert(loadfile("build-r07/usb/studio/afterglow.lua","t",{mm=mm,math=math,print=function() end}))
original()
