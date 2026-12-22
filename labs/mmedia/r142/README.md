# R142 · Prepare higher octaves

## Small Dusk example for R139

From labs/mmedia run `node r142/example.mjs /tmp/R142-Dusk` with a fresh destination. The preset and three mono PCM16 WAVs occupy 270,584 bytes together, plus the MIT licence. Keep the Waves directory beside Dusk.dspreset. Open that preset at ordinal 0 with R134 at e0f16135c36b. No reader change is needed.

Play keys 60, 72 and 84 one at a time, velocity 99. Expect about 3.5, 1.75 and 0.875 seconds. The 22,050 Hz copies cover 48–60, 61–72 and 73–84. This favours reliable reads over upper harmonics just above a split. The compact eight-page R134 simulation with five rolling pages had no missing frames on any of the 37 keys at 34 ms per request. At 68 ms even middle C breaks up. This is a generated test instrument. No card or board was used.
