-- Deliberate fault on K2. Keys, note-off and Panic remain native.
return {
  main = "blend", motion = "feedback",
  pads = {0, 16, 32, 48, 64, 80, 104, 127},
  turn = function(value, delta)
    while true do end
  end
}
