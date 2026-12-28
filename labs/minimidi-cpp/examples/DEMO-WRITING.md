# Checklist for the next miniMIDI demo

Use this during authoring. Keep review prompts and expected answers out
of the page and its download.

- [ ] Start with one change a musician can hear. Name the control, the
  sound that changes and the sound that stays put. Replace “Enable the
  second reader” with “Select Echo only to hear the repeat by itself.”
- [ ] Open the built page at phone width before reading the code. Can you
  reach Play and see what to follow? Keep the first action near the sound.
  Put memory arithmetic after the ordinary path.
- [ ] Demonstrate one value moving through time. Replace “advance succeeded”
  with “Now moved forward one block.” Keep the sample visible. Explain
  what zero means before asking someone to use a signed offset.
- [ ] Identify the owner of every limit. “The track cannot store five
  steps” is false here. The melody refuses five even though 900 blocks
  fit in its 1,021-block history. Trace the guard and test both sides.
- [ ] Give errors a recovery action. State whether playback stopped or
  data changed. Distinguish pause, mute, local restart and global reset.
  Test a valid action after a rejection.
- [ ] Separate the listening experience from any silent model. Check which
  values, clocks and buffers they actually share. Count channels, frames,
  samples and bytes separately. Label browser simulation and hardware limits.
- [ ] Run the guide from an extracted archive. Compare actual output with
  the explanation. Keep original credit, dependencies and build commands.
  Check keyboard focus, narrow layouts, downloads and the Labs link.
- [ ] Adapt windows-demo/verify.py to follow the visible action, observe
  the resulting data and check what must remain unchanged. A passing text
  match alone cannot demonstrate that the sound changed. Record a likely
  misunderstanding and arrange an independent read of the edited build.
