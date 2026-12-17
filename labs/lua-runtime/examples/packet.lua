-- Encode two nested notes with bit flags.
local fmt = mm.lua.compile(
  "'n'B 'flags'<1:3:4> 'notes'{'key'B 'vel'B}['n']")
local packet = fmt:pack {n=2, flags={1,3,7}, notes={
  {key=60, vel=92}, {key=67, vel=88}}}
print(mm.lua.hex(packet))
mm.config.set("chord", packet)
local data = fmt:unpack(mm.config.get("chord"))
for _, note in ipairs(data.notes) do
  mm.midi.send(1, 0x90, note.key, note.vel)
end
print("Held chord. Use panic to release.")
