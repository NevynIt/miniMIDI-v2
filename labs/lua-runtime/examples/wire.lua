-- UART 1 must be idle. Inspect the bytes on its port.
mm.uart.mode(1, "binary")
local frame = mm.lua.compile("be:'tag'B 'pitch'H 'label'p")
local message = frame:pack {tag=165, pitch=442, label="lead"}
print("sent", mm.uart.write(1, message), mm.lua.hex(message))
local reply = mm.uart.read(1)
if #reply > 0 then print("reply", mm.lua.hex(reply)) end
