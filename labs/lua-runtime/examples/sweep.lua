-- Start as a background script. Stop it from another port.
mm.dsp.patch("ring")
mm.synth.pattern({48, 55, 60, 62}, 72)
while mm.dsp.patch() == "ring" do
  local hz = 128 + math.sin(mm.time() / 640) * 90
  mm.dsp.set("carrier", hz)
  mm.sleep(25)
end
