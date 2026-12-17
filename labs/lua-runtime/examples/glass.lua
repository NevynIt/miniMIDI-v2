-- Filter the instrument through a real DSP VM patch.
mm.dsp.patch("lowpass")
mm.dsp.set("resonance", 0.82)
mm.dsp.set("cutoff", 840)
mm.synth.pattern({60, 63, 67, 74, 72, -1, 67, 63}, 82)
print(mm.dsp.patch(), mm.dsp.get("cutoff"), "Hz")
