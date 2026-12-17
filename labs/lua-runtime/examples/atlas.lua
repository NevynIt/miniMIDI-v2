-- Atlas. Build a soft reed and let the native pattern play through Echo.
local wave = {}
for i=0,1023 do
  local t = 2 * math.pi * i / 1024
  local y = math.sin(t) + 0.32*math.sin(2*t) + 0.12*math.sin(5*t)
  wave[i+1] = math.floor(21800 * y)
end

local fmt = mm.lua.compile("le:'wave'h[1024]")
local image = fmt:pack {wave = wave}
mm.synth.wave(image)
mm.synth.set("gain", 0.36)
mm.midi.route(1, 0)  -- CC 74 controls feedback and CC 1 controls blend.
mm.dsp.patch("echo")
mm.dsp.set("feedback", 0.45)
mm.dsp.set("blend", 0.55)
mm.synth.pattern({
  50, 57, 64, 65, -1, 69, 64, 57,
  48, 55, 62, 64, -1, 67, 62, 55,
  46, 53, 60, 65, -1, 69, 72, 65,
  45, 52, 60, 64, 67, 64, 57, -1
}, 100)
print("Atlas", #image, "wave bytes", mm.dsp.patch(), mm.dsp.get("feedback"))
