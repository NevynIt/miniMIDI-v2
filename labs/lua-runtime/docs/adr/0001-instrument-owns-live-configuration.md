# Keep the live configuration independent of Lua

The original USB and UART prompts used one long-lived Lua environment. miniMIDI needs several independent shells and must be able to reclaim Lua memory for synthesis after configuration. The instrument owns each applied setting, so closing the last shell can release its Lua state without stopping the music or undoing another player's edits.

This leaves the choice of interpreter layout open. An installed routing rule can keep working after Lua exits. A rule that calls a Lua function still needs a live interpreter, which must be accounted for as an open shell or background script.
