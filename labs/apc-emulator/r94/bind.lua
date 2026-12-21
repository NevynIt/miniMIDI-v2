-- Execute only the verified R90 setup, in an isolated build-time environment.
local keys = {"heat","tone","level"}
local cc = {}
local p = {
  instrument=function(path) assert(path=="REED.MMI") end,
  effect=function(path) assert(path=="EMBER.DVM") end,
  get=function(key) return key end,
  cc=function(n,key) assert(not cc[key]); cc[key]=n end
}
local program = assert(loadfile(arg[1],"t",{mm={project=p}}))
debug.sethook(function() error("budget") end,"",20000)
program()
debug.sethook()
local out = assert(io.open("build/r94/cc.inc","w"))
for _,key in ipairs(keys) do out:write(assert(cc[key]),",") end
out:close()
