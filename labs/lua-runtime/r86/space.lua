-- Space · K1 and the eight pads set echo mix. K2 moves feedback.
local churn = ...
local steps = {1, 3, 6}
return {
  main = "blend", motion = "feedback",
  pads = {0, 16, 32, 48, 64, 80, 104, 127},
  turn = function(value, delta)
    local step = churn and {1, 3, 6} or steps
    if delta < 0 then return value - step[-delta] end
    return value + step[delta]
  end
}
