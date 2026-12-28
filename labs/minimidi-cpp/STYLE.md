# Writing for miniMIDI C++ developers

Help someone make a musical decision before asking them to understand the implementation. Write as you would to a curious musician and engineer sharing your desk. A reader trying to add an echo should learn how much past audio is available before learning how the track finds a storage position.

## Edit the lesson before editing sentences

A developmental edit changes what the reader learns first, what they do next and what evidence they see. Start with the [recovery brief](RECOVERY.md). Open the rendered page at its permanent link with the navigation closed. Read the heading, first paragraph and first action before looking at the source. Write down what you think will happen and the first place you had to guess. Knowing the code makes this harder. Keep that first impression before investigating.

### Diagnose a page that sounds professional but teaches very little

Consider a draft that opens with “Resolve views per job”, lists template parameters, diagrams a transfer and ends with “Read history for a delayed signal.” Replacing “resolve” with “obtain” leaves the central problem intact. Nothing connects the delayed sound to a particular value in memory. A reader might keep a pointer across an advance to recover the earlier sound.

Make an outline of the existing page using only what the reader can do after each section. If the first three sections all say “recognize a name”, move the first useful action forward. For this draft, start with a click, trace one sample, explain why the offset changed, then explain storage and finally external transfers. Keep the lifetime rule beside the first pointer. Moving every constraint to a final warning would make the first example unsafe to copy.

### Worked replacement for the first screen

> To start an echo, find a sound that has already played. Here we write a click, move forward one block and find the same click one block behind us. The program prints a number so you can follow the change without an audio device.
>
> A block groups 32 moments of sound. We only need one channel, so each moment has one sample, a number representing the signal. We will put 12000 in the first sample and leave the rest silent.

Build the following complete program as C++17 with the library include directory on the compiler search path.

```cpp
#include <minimidi/windows.hpp>
#include <cstdio>

int main() {
    minimidi::Pcm sound[8]{};
    minimidi::Track<minimidi::Pcm, 8, 2> track;
    if (!track.prepare(sound)) return 1;
    {
        auto* now = track.edit(0);
        if (!now) return 2;
        now->sample[0] = 12000;
    }
    if (!track.advance(1)) return 3;
    const auto* earlier = track.read(-1);
    if (!earlier) return 4;
    std::printf("%d\n", int(earlier->sample[0]));
}
```

> The program prints 12000. The array holds eight blocks. We reserve two ahead and one for now, leaving five behind. Keep the array alive and exclusively available to the track. Preparing it clears every position.
>
> The pointer returned by edit tells us where to write. A null pointer means we cannot use that block, so the program exits before writing. The braces end our use of the pointer before we move forward. We must also finish using local pointers before submitting a transfer.
>
> The click stays in block zero. Once block one becomes current, we ask for the click with an offset of −1, meaning one block back. Change just the read offset to zero and run again. You get zero because we left block one silent. If the call returns a null pointer, the program exits before printing. Missing access and a sample of zero mean different things.

The before version made the reader translate a rule into an action. The replacement names the musical goal, narrows the claim to a printed value and demonstrates one change. It gives the pointer a purpose and a visible end. The next section can show how to mix the saved signal with the present one. Link the [compiled lesson](documentation/windows.cpp) for the full range of calls. Keep exact signatures in the generated reference.

### Decide where the harder material belongs

For ordinary playback, show a successful local read before introducing a second reader. When the second reader appears, introduce the problem it creates. A slow reader might still need the very slot the track wants to reuse. Show a failed advance, the unchanged position and the safe point to retry. Then explain the ticket that identifies the loan. Keep synchronization and cancellation rules beside the external call. The [approved source](../contract-design/web/D01/contract.hpp) gives the boundaries in lines 20–27, 46–78 and 80–108.

For another header, repeat this process with its own smallest useful action. For a musical message, for example, begin with the note a player wants, show what the program actually produces and distinguish a message from audible sound. Find a real example and its error path before promising a result. Never transplant the audio limits into an unrelated lesson.

## Build the explanation

1. **Understand.** Name the goal and observable result in a short opening that stands alone. Keep experiment numbers in research notes.
2. **Try.** Give one action, what to hear or see and how to reset. Identify simulations. Let the reader start sound deliberately.
3. **Use.** Link a compiled example. Describe the inputs, the expected result and what to do if the call fails.
4. **Reference.** Link directly to the generated declaration, including the correct overload. Use the extracted spelling and qualifiers. Keep private details clearly labeled.
5. **Implementation.** Explain costs, storage, timing and dependencies where relevant. Identify who owns each resource and when access ends.
6. **Research.** Link the evidence for restrictions and design choices. If the reason is unknown, ask the technical owner and leave the rationale open.

Give each level a direct link. Omit irrelevant sections. Keep essential restrictions beside the action they govern.

Use complete sentences and one idea per paragraph. Address the reader as “you” for actions they control. Name the component for actions the system performs. Replace “processing of the request occurs” with “the worker processes the request” only when the worker is known. Make every pronoun unambiguous. Prefer familiar verbs to stacks of nouns. Drop promotional adjectives and assurances such as “simply”, “obviously” and “trivially”. Keep the extra sentence that explains a consequence.

## Terminology rules

Use **miniMIDI** in prose and preserve exact C++ names such as `minimidi::Track` in code formatting. Expand unfamiliar abbreviations at first use in each independently readable topic, for example “pulse-code modulation (PCM)”. Keep `Pcm` intact. Explain unfamiliar language features before using them.

Start with the existing domain glossaries. Follow the [shared schema](documentation/glossary/README.md) for preferred names and context. Use one name per meaning throughout prose, controls, captions and errors. Keep synonyms for search. If two sources disagree, record both senses and ask the owner before merging them.

| Write | Meaning in the Windows pilot |
|---|---|
| block | An interval of 32 frames. The C++ type `Block` represents its absolute index within a performance. |
| window | The data for an interval. `Window` names the template parameter for the data type. |
| slot | One reusable storage position. Its contents can change as the track advances. |
| history | Capacity in blocks before the current block. Early history can contain silent padding. |

Use **must** for a requirement, **should** for advice, **may** for permission and **can** for capability. State uncertainty explicitly. Preserve prohibitions, conditions and exceptions. Distinguish compiler rejection, caller obligations and runtime checks. Never imply that a caller obligation is enforced.

Give units, inclusive or exclusive bounds and the reference point for offsets. Separate payload bytes from object overhead. Label calculated costs, projections and measurements separately. For measurements give the target, build, workload and evidence. Avoid promises about a device based on a simulation.

## Worked edits

These draft sentences are invented for review practice. The corrections follow the miniMIDI Contract Design [Windows snapshot](../contract-design/web/D01/contract.hpp), lines 7–63. Recheck against the integrated header before publication.

**Choosing storage.** Draft — “Pick enough slots for the delay.”

Edit — “To keep five past blocks and prepare two ahead, reserve eight slots. The current block uses one. Eight PCM windows occupy 512 bytes, plus the separate track object.”

Why — The history calculation subtracts both the current block and the future reservation. Each PCM window occupies 64 bytes.

**Correcting a build error.** Draft — “Try six slots and check whether setup succeeds.”

Edit — “The compiler rejects six slots. Choose a nonzero power of two no greater than `INT32_MAX`, such as eight. Set `Future` below `Slots`.”

Why — The template checks these limits before setup. A power of two lets the track wrap positions with the mask `Slots - 1`.

**Handling setup failure.** Draft — “Call prepare again to reset playback.”

Edit — “Keep the array alive and reserved exclusively for the track. On success, `prepare` clears every window and sets the current block. It returns `false` without changing the array if the track is already prepared or if `start` exceeds `last_block - Future`. For an unprepared track, choose a start that leaves room for the future blocks and retry.”

Why — The track retains a pointer to caller storage. Both checks precede the clearing loop.

**Reading audio.** Draft — “A missing block is silent.”

Edit — “Check the pointer returned by `read` before using it. A null pointer means the window is unavailable. For example, a transfer may be writing to it. Finish using any local view before advancing the track or submitting a transfer.”

Why — Unavailability and readable silent padding require different handling.

## Teach a term where it becomes useful

A heading can hide a missing definition. Cover the heading and read “A window holds the data for one block.” Someone who has only used a music sequencer may picture a screen or an entire section of a song. Place the data beside its use instead.

> We keep the 32 samples for this channel together. That group of data is one window. An array position that holds a window is a slot. The track reuses the slot when it no longer needs those samples.

A *track window* spans several blocks. Draw two rows of block numbers before and after an advance. Label the rows with time and label the storage positions separately. A picture of eight unlabelled boxes invites the reader to confuse slot zero with block zero forever. Check the caption against the same numbers as the code.

For a glossary preview, read the title and first sentence in isolation. “A transfer lets an external agent access one window under the track owner’s control” needs three prior definitions. “A transfer gives another reader or writer temporary access to one block of a track” identifies who does what and for how long. In the full entry, explain how to recognize failure and what to do. In the article, teach the action even if the reader disables previews. Keep the original citations and choose the sense explicitly using the [glossary guide](documentation/glossary/README.md).

## Audit an instruction at the point of use

Read a paragraph once for the story. Then imagine a reader arriving from a search result with the preceding screen covered. Open that exact address. Start at the first visible line and follow the first instruction literally. A correct warning above the landing point can still be missing for this reader.

For each caution, reconstruct the event in your notes. Who controls the next action? What must happen first? What goes wrong if they skip it? What would they see on success or failure, and how could they proceed safely? Check the answer against the implementation. Write only the missing connections into the page. A caption, the preceding sentence and a visible result can share the work. A closed disclosure or a hover preview cannot carry a prerequisite.

Choose a disposition for each instruction.

| Decision | Counterexample | Better treatment |
|---|---|---|
| Keep | Expanding “Press Play” into a paragraph about the browser audio clock delays the first sound. | Keep the short command beside the button and tell the listener what to hear. |
| Explain | “Check it before writing” identifies neither the failure nor its consequence. | Name the pointer, the unavailable block, the access to skip and where to look for the cause. |
| Move | Starting the first recording with the maximum ticket count makes a remote limit sound like a likely setup error. | Put exhaustion in the method reference. Keep the instruction to send nothing on a null result beside the submission. |
| Remove | “Try again” after a failed transfer can suggest sending a second request while the first is active. | Remove the unconditional retry. Identify what must change before another attempt. |

### Work through a failed write

**Weak edit.** “Always validate the pointer.” More emphasis leaves the reader guessing how a pointer can be invalid.

**Useful edit.** “Ask for the block with `track.edit(1)`. The pointer tells you where its samples live. If `!next` is true, you have no block to write to. Skip the write. Check that preparation succeeded, that the track reserves a block ahead and that nobody holds this slot for a transfer. When you get a pointer, finish writing before advancing or starting a transfer.”

Use the local variable name from the actual example. If the example returns from the program, say so. If processing continues in a running instrument, describe what work can safely be skipped. Never turn a suggested recovery into a library guarantee. In particular, a valid pointer can lead to a silent sample. A null pointer has no sample to inspect.

### Separate a prediction from an error path

Compare three superficially similar lines in the [lesson](documentation/windows.cpp).

- `assert(block)` checks the lesson’s prediction that a pointer exists. With assertions enabled a false prediction stops the program. It does not repair the missing access.
- `assert(!track.advance(6))` checks that the move was refused. Here the expected failure makes the test pass. Show the unchanged current position and the reason the held slot matters.
- `assert(track.prepare(storage))` also performs setup. If `NDEBUG` disables the assertion, setup disappears. A later write can then try to use a null pointer. Keep the build warning at every entry where the example can be copied, including the complete-program anchor.

For application code, show the ordinary call and a branch on its result. The [starter](starter/main.cpp) calls prepare in an `if` and returns a nonzero status on failure. In a shell, check the status immediately after running the program. A quiet terminal alone cannot distinguish that early exit from successful completion.

When auditing another header, preprocess its teaching example with and without assertions and compare the operations that remain. For this pilot, run the following from the library directory. The first command shows two preparation attempts in main. The second shows none. Use preprocessing only for this comparison. Do not execute the incomplete variant.

```sh
c++ -std=c++17 -Iinclude -E -P documentation/windows.cpp | sed -n '/^int main()/,$p' | grep -c 'track.prepare(storage)'
c++ -std=c++17 -DNDEBUG -Iinclude -E -P documentation/windows.cpp | sed -n '/^int main()/,$p' | grep -c 'track.prepare(storage)'
```

A zero count makes `grep` exit with status 1. In a scripted check, account for that expected result and separately check that preprocessing succeeded.

### Give each verb an actor

“Cancel, complete and reuse the buffer” collapses three different moments into one. Trace the last access in the [Windows contract](../contract-design/web/D01/contract.hpp), lines 80–108.

> The owner is the code that calls the track methods. It lends a block to a worker, such as a recorder, by sending the data pointer and ticket together. The worker finishes accessing the samples and sends the unchanged ticket and outcome back. The application must coordinate both exchanges so each side sees the other’s finished writes.
>
> Asking the worker to cancel cannot prove it has stopped. Until you have confirmation, keep the storage alive and skip work that would conflict. Only the owner calls `complete`. Check its return value before assuming the loan has ended. A rejected ticket leaves the track unchanged.

Now test the counterexample. A matching ticket with a failed receive can still be accepted. The owner sees true, but the replacement is empty. A failed borrow preserves the original data. Finally, separate reuse of a slot from reuse of a track address. Before placing a new track at the same address, drain every callback, including duplicates. Otherwise an old report could match a new request.

### Check the starting state before counting steps

“Read −1 to see the click” works at only one point in the inspector sequence. Start once from a fresh page, once after an extra advance and once after a write. If the same instruction gives different results, name the starting state and the least disruptive way to restore it.

> To repeat the experiment, press Restart track. Look for block 0 and 12000 under +2. Advance three times. At block 3 the click sits at −1. If the melody is playing, it continues while you restart the inspector.

Avoid resetting unrelated work. “Reset all” would also stop playback and restore the sound controls. For a refused edit, distinguish an unchanged sample from an unchanged screen. The action log can update even when the write fails.

### Decide what the reader needs to see

State the likely mistaken prediction before choosing a visual. Compare the smallest alternatives independently of the prose edit.

| Mistaken prediction | Choice and reason |
|---|---|
| A null pointer means a zero sample. | Use words and the guarded line of code. An all-zero waveform would reinforce the mistake. |
| Block 8 needs a ninth slot. | Reuse the two rows in Architecture. Label block time separately from storage and show where slot 0 is reused. A list of eight addresses hides the change over time. |
| Advancing moves the sound into another physical box. | Use the existing inspector to follow the offset. Explain that its boxes show positions relative to now. Pair it with the fixed storage example. Another player would add controls without showing the missing relationship. |
| The worker stopped when the owner requested cancellation. | A short ordered account of request, last access, confirmation and completion is sufficient. A timer would imply a guarantee the API never makes. |

Read each caption before revealing the explanation. Identify what the labels count and what stays fixed. For an interaction, make one change, check the outcome and restore the initial state by keyboard and touch. Repeat with sound off and without relying on motion, color or hover. Keep the result in text. Use compiled behavior or a checked trace for any model. Record the rejected alternative and what a new reader still had to guess.

## Read the result cold

The author, editor and reviewer each open the actual rendering independently. For a first visit, use a fresh browser context with no search history. Enter once through the main page and again through a deep link. Put away source files and previous review notes. Follow the visible instructions literally. Record the first guess, pause, wrong turn or missing prerequisite in the reader’s own words. Do not repair a confusing page by explaining it aloud.

Repeat with previews off, then with keyboard focus and touch on a narrow screen. Read captions beside their diagrams. Check the words visible in loading, success, failure and reset states. Download the same files a reader receives and run the printed commands. Inspect the result before consulting the implementation. A passing build can coexist with a reader who cannot tell whether the demonstration makes sound.

When a reading fails, locate the earliest sentence that allowed the wrong interpretation. If someone expects the silent inspector to change the melody, explain the two independent tracks before the first inspector action. A note below the results comes too late. Revise the sequence, replay it from a clean start and return the candidate for fresh independent reading. Authors and editors know the intent. Their walkthroughs cannot replace a blind reader. Keep evaluation tasks, answers and feedback private. Never reuse a reader who has seen feedback.

### Keep independent reading separate

For the [instruction and visual review](WORKFLOW.md), use separate fresh GPT-6 Luna low sessions for unassisted use and for critical reading. Give each only the rendered material allowed by the stage. Keep the article source, expected outcomes, project history and prior reports out of both sessions. An editor who knows the code can verify a quote or reproduce a failure later. That editor cannot supply a fresh first impression.

For each material finding retain the exact visible words, revision, address, starting state and observed consequence. Distinguish an observed failure from a plausible mistaken inference. The author records a disposition and rationale against the finding. An independent reviewer repeats the check on the edited revision and records what happened. Leave unresolved items open even if every link and example passes.

## Record the editorial decision

For each substantial page, save a short record in stage evidence. Include the following information even if the page needed no changes.

| Record | Worked example for the lesson above |
|---|---|
| Goal and entry point | Find a previous click from a direct link to the lesson. |
| Action and observable effect | Advance one block and read a sample. The console prints a number. |
| Likely misunderstanding and repair | Keeping the old pointer looks convenient. End its scope before advancing and request a new view. |
| Source for each restriction | D01 lines 20–27 for local access and template constraints, 40–53 for capacity and preparation, 55–78 for access and movement. |
| Verification | Compile the printed program and repeat with the one changed offset. Record the actual output, viewport, input method and any remaining confusion. |

Apply the same approach to comments, tutorials, reference entries, diagrams, demos, glossary text, errors, navigation, downloads and credits. Short controls can share the record for their page. Record paths, original and edited commits, dated editor attribution, before and after wording, source links, open questions and decisions. Retain original notices, check reuse rights and record adaptations locally and in the registry.

The independent editor checks units, limits, ownership, failure, timing and guarantees against the source. Escalate an ambiguity to the technical owner. Leave executable code, declarations, requirements, example behavior and architectural decisions intact. The owner verifies meaning and the independent reviewer checks the exact candidate against executable and reader evidence. Record both verdicts. Repeat affected checks on any new revision. Unresolved questions or missing approvals block publication. Readability scores and automated checks can point to problems but cannot grant approval.

## Editorial influences

These conventions adapt the [approved plan](PLAN.md) §§4–8 and its §11 bibliography. The following links credit the original guidance via that bibliography.

- Google’s [tone guide](https://developers.google.com/style/tone), [abbreviations](https://developers.google.com/style/abbreviations), [clear sentences](https://developers.google.com/tech-writing/one/clear-sentences) and [self-editing](https://developers.google.com/tech-writing/two/editing) inform the voice, first-use rules and separate reading passes.
- The [Microsoft Writing Style Guide](https://learn.microsoft.com/en-us/style-guide/brand-voice-above-all-simple-human) informs direct, approachable instructions.
- GitLab’s [language guidelines](https://docs.gitlab.com/development/documentation/styleguide/language/) and [documentation workflow](https://docs.gitlab.com/development/documentation/workflow/) inform consistent naming and review responsibilities.
- [Write the Docs](https://www.writethedocs.org/guide/writing/style-guides/) informs the project-specific conventions and worked edits.
