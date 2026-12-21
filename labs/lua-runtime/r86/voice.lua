-- Voice · K1 and the eight pads set gain. K2 moves the echo mix.
local churn = ...
local steps = {1, 2, 4}
return {
  main = "gain", motion = "blend",
  pads = {0, 12, 24, 36, 46, 60, 80, 100},
  turn = function(value, delta)
    local step = churn and {1, 2, 4} or steps
    if delta < 0 then return value - step[-delta] end
    return value + step[delta]
  end
}
