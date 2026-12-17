-- The Atlas phrase from miniMIDI's Lua lab. The script ends before the first note.
local keys = {
  50,57,64,65, 0,69,64,57, 48,55,62,64, 0,67,62,55,
  46,53,60,65, 0,69,72,65, 45,52,60,64, 67,64,57, 0
}
seq.tempo(100000)
seq.steps(1,2,#keys)
for index, key in ipairs(keys) do
  if key > 0 then seq.note(1,2,index,key,96,seq.step-100) end
end
seq.launch(1,2)   -- Launch B at the next shared bar, then close Lua.
