-- Stretch an octave to thirteen equal steps.
for k=0,127 do
  mm.buffer.write("tuning", k, 440 * 2^((k-69)/13))
  mm.buffer.write("velocity", k, math.floor(127*(k/127)^2))
end
mm.midi.route(1, 0)
mm.synth.pattern({57, 61, 64, 70, 64, 61}, 98)
print("Thirteen steps per octave")
