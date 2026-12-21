-- Offline stand-in for the R08 catalog. Only expose the five setup calls.
local seen = {}
local p = {}
for _,k in ipairs({"instrument","effect","wire","load","tempo"}) do
  p[k] = function(...)
    assert(not seen[k])
    seen[k] = {...}
  end
end
local setup = assert(loadfile(arg[1], "t", {mm = {project = p}}))
debug.sethook(function() error("setup budget") end, "", 20000)
setup()
debug.sethook()
assert(seen.instrument[1] == arg[2] and seen.effect[1] == arg[3])
assert(seen.wire[1] == "keys2" and seen.wire[2] == arg[4])
assert(seen.load[1] == arg[5] and seen.tempo[1] == tonumber(arg[6]))
for path, magic in pairs({[arg[2]] = "MMI1", [arg[5]] = "SQC1"}) do
  local f = assert(io.open(path, "rb"))
  assert(f:read(4) == magic)
  f:close()
end
