-- Competing writes are intentional. Run from two ports.
for i=1,36 do
  mm.buffer.write("wave1", math.random(0,1023), -32768)
  mm.synth.set("gain", math.random() * 0.55)
  mm.sleep(60)
end
print("Last gain", mm.synth.get("gain"))
