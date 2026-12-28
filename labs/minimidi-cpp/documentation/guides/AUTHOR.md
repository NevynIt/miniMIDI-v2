# Handing a guide to the next author

Keep this file and check.py out of the site. Publish play.md by section. The second-level headings are existing page or article keys, including the case and double colon in nested classes. Hide the keys. Use the existing page title, then promote the first level of visible headings to match the page hierarchy. Render paragraphs, inline code and escaped fenced code. Preserve blank lines inside programs.

Replace the old introductions, including the starter commands and tutorial lesson strings. Keep the download action next to Run the starter, the complete checked program after the tutorial opening and each original windows.cpp excerpt immediately after its matching step. Keep step anchors and class links stable. Place class narratives before extracted declarations and member details. Link mentioned classes, recipes, demo and headings through the site link helper. Pair Borrow with Transfer and Replace with Ticket in both directions. Keep diagrams, search, glossary context, private labels, source links, demo controls, credit records, Emscripten notices and license intact. Never infer a member's contract from the surrounding narrative. Recheck snippets after rendering by comparing code text with the source fences.

## Page map

Paths are relative to the lab. H means include/minimidi/windows.hpp and covers both declarations and owner obligations in comments. W means documentation/windows.cpp. Each row gives the purpose, action, evidence and likely wrong inference.

| Key | Goal and action | Source | Watch for |
|---|---|---|---|
| start | Diagnose clipping by changing the mix and check | starter/main.cpp and CMakeLists.txt, web/miniMIDI.tar.gz | Expecting sound or leaving the original test |
| concepts | Size a delay by counting frames | H Pcm and Block, assumed example rate | Counting stereo samples as time |
| minimidi/windows.hpp | Choose storage or clock index | H aliases and types | Expecting playback |
| class-Pcm | Mix and move a hit | H sample and add | Assuming bounds checks or delayed clipping |
| class-Track | Prepare, write ahead and move | H assertions, prepare, locate, cell, advance and owner comments | Treating a pointer as permanent or a target as a distance |
| tutorials | Run one continuous example | W main | Disabling assertions |
| step-Setup | Reserve an array | W Setup, H prepare | Reinitializing by preparing twice |
| step-Mix | Put a softer hit ahead | W Mix, H edit | Confusing frame and block offsets |
| step-Advance | Recover the peak | W Advance, H last_block | Expecting a rewind |
| step-Borrow | Predict blocked reuse | W Borrow, H advance | Assuming a partial move |
| step-Replace | Recover from short input | W Replace, H receive and complete | Expecting old content after failure |
| class-Track::Transfer | Copy and release audio | H begin, borrow, receive and timing comments | Assuming one transfer per slot |
| class-Track::Ticket | Reject a stale return | H Ticket and complete | Equating accepted ticket with successful input |
| headers | Find the pilot | PLAN.md mapping, RECOVERY.md | Assuming all guides exist |
| api | Locate a member | documentation/windows.py classes | Calling private helpers |
| architecture | Trace storage | H base and cell, documentation/windows.py diagrams | Reading includes as audio flow |
| cookbook | Pick a step | W sections | Running an isolated excerpt |
| playground | Compare sound and inspection | web/demo and examples | Expecting inspector edits in playback |
| glossary | Choose a meaning | documentation/glossary | Assuming sequencer semantics |
| research | Check design against simulated use | provenance.json and W | Inferring hardware timing |
| downloads | Extract the package | web/miniMIDI.tar.gz | Copying config alone |
| credits | Trace original work | documentation/build_site.py credits, references.json | Losing example attribution |

## Repeat the method on another header

Pick one audible or visible change. Write down who initiates it, what remains alive, and the first operation that can fail. Read both the implementation and the comments. A pointer can remain physically valid after the permission to use it ends. Turn that distinction into an example with visible scopes. Start each linked class from an empty browser tab and check whether the first action still makes sense.

**Before** “Resolve once per job per port.”

**After** “When you mix this block, ask edit for your output pointer once. If it is null, skip that output. Finish writing before you advance or send a block to the recorder.”

“Keep the pointer until the address changes” sounds helpful but fails when a slot is reused. Show the braces and check a newly acquired pointer after advancing. Never test a lifetime rule by deliberately using an expired pointer.

**Before** “Validate completion.”

**After** “The writer stopped after a failed take. Return its original ticket with false. If complete returns true, the track accepted the report and cleared the block.”

“Retry whenever complete returns false” could loop forever on an old ticket. Keep the second take active while delivering the first report twice. Check that the new slot stays protected. This is the Ticket program in play.md.

For the next header, pair a normal action with one changed input and a safe failure. Compile the exact displayed text against the distributed headers. Extend check.py with the new program and expected result, including a check that distinguishes two plausible readings. Reopen the output at phone width, follow links from the middle of the lesson and record ambiguities for the editor. Leave independent assessment material out of publication.

## Audit a landing point before handing it on

Open the permanent link with previews off. Hide the paragraphs above the target. Find the first action someone can copy and run. If it depends on an earlier step, put the prerequisite on that path too. For a program, take the warning along in a source comment. Compare the first screen with the copied file. tests/site.cjs checks the lesson and its excerpts separately.

For example, “Check it before writing” leaves two plausible interpretations. A pointer can be absent, or it can point to samples whose values are zero. Name the operation, show what the failed check prevents and give the caller a choice that the lesson cannot make for them. The lesson stops at assert(block). A mixer can skip that write and obtain a fresh pointer later. Never demonstrate the danger by executing a lesson whose setup was compiled out.

For a control, deliberately start one step late. At block 4 the same −1 read gives zero. Explain how to return to a known state, then test the sequence again. For a rejected edit, distinguish the unchanged samples from the new log entry. See examples/windows-demo/verify.py. Use a fixed-address table for reuse because a moving time display hides the storage identity. Keep both paths usable independently. Record what you kept and why as well as what changed.

## Diagnose a correct result that still misleads a reader

Start at the exact heading in the report. Cover the example above it. For each instruction built around a return value, find every branch that produces that value. Ask whether they all permit the same next action.

For example, “If completion fails, wait for the matching report” can leave a mixer waiting forever. Follow one duplicate through two moments. Before the next take starts, the owner has nothing outstanding and can discard the duplicate. During the next take the owner must also protect the new writer's slot. In both cases complete returns false. Now change the argument instead. A matching report of failed input returns true and clears the slot. Pair tests/a07.py, which exercises the states, with the direct passage check in tests/site.cjs. Neither a passing program nor a keyword match establishes reader comprehension.

For a suspected duplicate declaration, compare the source up to the semicolon, the two extracted names and ranges, then the adjacent rendered links. With slots and future, the common prefix belongs to one declaration. Trimming it would falsify the extracted signature. Give each link its own member name and purpose, preserve the code verbatim and explain the shared prefix wherever a reader lands. Follow each link from the class and from search, compare the destination and navigate back. Inspect narrow layouts with previews off before handing the result to fresh readers.
