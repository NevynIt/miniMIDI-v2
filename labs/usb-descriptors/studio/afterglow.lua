-- Afterglow. Orbit plays in 3, 7 and 4. One MIDI note becomes a chord.
local S, midi = mm.studio, mm.midi.send
local roots = {50, 50, 48, 48, 46, 46, 45, 45}
local scenes = {0, 0, 1, 1, 0, 2, 1, 0}
local last, held = -1
local function release()
  if held then midi(2, 129, held, 0) held = nil end
end
while true do
  local t, bpm, playing = S.clock()
  if not playing or t < last then break end
  if t ~= last then
    last = t
    local i, step = (t // 16) % 8 + 1, t % 16
    if step == 0 then
      S.send("scene", scenes[i])
      print("Afterglow", i, bpm)
    end
    if step == 0 or step == 10 then
      release()
      S.send("minor", (i <= 2 or i >= 7) and 127 or 0)
      held = roots[i] + (step == 10 and 12 or 0)
      midi(2, 145, held, step == 0 and 74 or 55)
    elseif step == 7 or step == 14 then
      release()
    end
    local sweep = 8 - math.abs(step - 8)
    S.send("param", 74, 11 + sweep * 9)
    S.send("bus", 1, 1, 26 + sweep * 5)
    if step % 4 == 0 then mm.dsp.cc(1,74,24 + 6 * sweep) end
  end
  mm.sleep(24)
end
release()
