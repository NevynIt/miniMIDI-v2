# Hear the same note twice, at two pitches

Build the player to hear a plucked tune with a softer repeat. Then use
the separate silent inspector to follow a click and edit it after the
track has moved past it.

## Open the player

The ZIP contains buildable source. Extract it in a fresh directory. Start in the folder containing LICENSE
and include/. On Linux, activate Emscripten 3.1.64 and use Bash and Python 3.

```sh
bash examples/windows-demo/build.sh /tmp/site/demo
```

Open `/tmp/site/demo/index.html` in your browser. Keep the output files
together. The player runs offline. The miniMIDI link leads to the Labs
index at /minimidi when the site is hosted.

## Listen to the repeat

1. Press Play. Follow the outline across the 16 steps. A tall bar in
   Original has a matching bar three steps later in Echo. The last few
   echoes wrap around to the start.
2. Select Raise echo one octave. Listen for a high answer to each low
   pluck. Select Echo only to hear that answer by itself. The bars still
   show both sounds because they measure signal strength before mixing.
3. Clear Echo only. Choose 120 ms to bring the answer closer. Try 600 ms
   to stop the loop. The melody accepts one through four steps of 120 ms.
   Five would fit in memory, but the melody refuses that setting.
   Choose 360 ms and press Play again.

Use Tab to reach a control, Enter to press a button, Space to switch a
checkbox and arrow keys to adjust volume or delay. Pause keeps your place.
Mute keeps time running silently. Stop rewinds the loop.

## Move through the silent track

The inspector lets you move one block of 32 audio frames at a time.
Press Restart track. At block 0 look for 12000 in the first sample of a block two places ahead.
Advance three times. The same block now sits one place behind you.
At block 3, read 12000 at offset −1, then write −6000 and read the first sample again.

The melody keeps playing because the inspector has its own storage.
Restart track resets only those eight blocks and the inspector controls, position and log. Repeat from Restart track after an extra advance or edit.
Reset all stops the melody and restores both examples.

## Follow the code

The miniMIDI Contract Design Consumer Engineers wrote the melody in
`examples/D01/listen.cpp`. One reader copies the current block. The
octave switch changes the stored block on the next turn. The second
reader comes back later for the echo. The inspector in `lab.cpp` uses the
click values from `examples/D01/examples.cpp` and shows sample 0 instead
of sample 11 so you can watch the first sample move.

To check the built player, install Python Playwright and its Chromium
browser. From the same source folder run the following command.

```sh
python3 examples/windows-demo/verify.py /tmp/site/demo
```

The check reads browser audio data and exercises the controls without
requiring you to hear the sound.
