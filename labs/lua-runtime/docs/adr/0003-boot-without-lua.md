# Boot into a playable configuration without Lua

Making a startup script the only description of a sound would make a failed script or insufficient Lua memory a performance failure. Store a validated configuration that miniMIDI can restore independently. A startup script may customize it, and its failure must leave the instrument playable.

Start from factory defaults, restore valid saved settings and stage any changes requested by `boot.lua`. Validate before applying. On failure discard the staged changes, report the error and use the last valid settings. Release unused Lua memory before playing. Saving the configuration and saving the script are separate, explicit operations.
