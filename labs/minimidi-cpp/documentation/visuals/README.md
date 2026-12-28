# Choosing a teaching aid for Windows

## Decision log

I opened Architecture, Track, Borrow and Replace at 320 and 1280 CSS pixels.
At 320, the original preformatted diagram put “Future” on its own line
and split blocks 7 and 8 away from their rows. At 1280 the labels fit,
but neither row named the memory locations. These are author observations.
The predictions below are risks to check with readers, not reader findings.

| Likely prediction | Decision and reason | Alternative considered |
|---|---|---|
| Moving forward copies every sound to a neighbouring slot. | Replace the time rows with one row per physical slot. Compare the same address across two clock positions. Slot 6 keeps block 6 while the offset changes. Slot 0 gets a new block. | Narrower text fixes wrapping only. Rotating a ring could suggest that the stored samples rotate too. |
| A late recorder lets the track move partway. | Keep the failure beside the comparison in words. The right column applies only on success. Explain the difference between the tutorial's jump from 1 and this last step from 5. | A disabled advance button would hide what a real call returns. An animated partial move would imply a state the call never produces. |
| The sound has to change when its offset changes. | Reuse the silent inspector. Move the click from +2 to now, then restart. The diagram orders rows by memory address. The inspector orders boxes by time. | A second stepper would repeat the same experiment and require another reset path. The audible echo alone cannot identify the slot. |
| Sending a ticket releases the slot immediately. | Replace the arrow chain with short instructions naming the owner, the reader and the last read. Carry the null check and late return recovery into the section. | A timeline with a fixed delay could imply a guaranteed completion time. The existing Ticket program already exercises a duplicate. |
| Files to the left of an arrow stay on the left on a phone. | Split the include chain at windows.hpp and name the direction in words. | A dependency explorer would add controls for a two-level relationship. |

## Keep the comparison honest

For the next header, pick one thing the reader might think moves. Hold it
fixed on the page and label what changes, with units. Here the row is a
storage location, the column heading is an absolute clock position and
the parentheses give a distance from that position. Test a boundary where
the two explanations make different predictions. Showing only the current
block would miss the collision between the oldest block and a future one.

The build runs slots.cpp with assertions enabled. It sets distinct sample
markers through edit, maps read pointers to array indices and records
indices rather than retaining views. It checks the rejected move with a
live loan, then the cleared new slot and seven preserved markers after
completion. The C++ output supplies the table. Python formats the offsets.
This is a synchronous example. Assertions make a failed prediction stop
the build. An application must check the call and handle failure even
when assertions are off.

From labs/minimidi-cpp, source /tmp/minimidi-cpp/env and run
`python3 -B documentation/visuals/preview.py`. The private build runs the
focused checks and tests/site.cjs. It redirects the final HTML write to a
temporary copy and uses browser interception without starting a server.
The site and demo both have a history fragment. Check the destination
document as well as the fragment. Verify the table without color, hover,
motion or audio, then enter through Borrow and Track with keyboard and touch.
Keep the generated site and this author note separate.
