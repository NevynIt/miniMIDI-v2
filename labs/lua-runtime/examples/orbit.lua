-- Draw a 1,024-sample wave, then leave it playing.
local tau, wave = math.pi * 2, {}
for i = 0, 1023 do
  local t = tau * i / 1024
  local y = math.sin(t) + 0.42 * math.sin(3*t)
  wave[i+1] = math.floor(21000 * y)
end

local fmt = mm.lua.compile("le:'samples'h[1024]")
local bytes = fmt:pack {samples = wave}
mm.synth.wave(bytes)
mm.synth.set("gain", 0.45)
mm.synth.pattern({60, 67, 72, 75, 67, 63, 70, 67}, 104)
print("Orbit installed", #bytes, "bytes")
