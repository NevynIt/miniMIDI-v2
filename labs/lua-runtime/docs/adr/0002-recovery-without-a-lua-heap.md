# Keep a recovery console without reserving a Lua heap

Reserving memory for a guaranteed interactive Lua shell would reduce the capacity available to the instrument even during a performance with Lua dormant. Let synthesis use that memory and allow a new shell to fail cleanly. Keep a small native recovery console available in that condition and count its fixed cost in the measurements.
