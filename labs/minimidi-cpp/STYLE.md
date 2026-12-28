# Writing for miniMIDI C++ developers

Help someone make a musical decision before asking them to understand the implementation. Write as you would to a curious musician and engineer sharing your desk. A reader trying to add an echo should learn how much past audio is available before learning how the track finds a storage position.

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

## Editorial checklist

Apply to every new or substantially revised comment, reference, guide, tutorial, example explanation, glossary entry, diagram caption, demonstration instruction, error, architecture note, credit, navigation label and interface string.

- [ ] The author preserves the original revision, lists affected paths and links declarations, examples and evidence.
- [ ] An independent Technical Editor reads for purpose without project history, checks the sequence of actions and resolves jargon, pronouns and inconsistent terms.
- [ ] The editor compares each change with the original for obligation, units, bounds, ownership, lifetime, execution context, effects, failure and recovery. Flag ambiguity for the owner. Never change code, declarations, requirements, architecture, resource guarantees or example behavior in an editorial pass.
- [ ] Check links, abbreviations, terminology, credits and example correspondence. Keep local attribution, original notices and registry references. Record adaptations and check redistribution rights. Treat readability scores as advice.
- [ ] The technical owner verifies meaning against the implementation. The Independent Reviewer checks the exact edited revision against source and executable evidence. Resolve questions and repeat affected checks after edits.
- [ ] Record all passes before publication. Missing approval or an unresolved semantic question blocks publication.

Copy this record into stage evidence for each reviewed set.

| Paths and original SHA | Edited SHA | Editor, date and changes | Owner and semantic verdict | Independent reviewer and evidence | Open questions and publication decision |
|---|---|---|---|---|---|
| | | | | | |

## Editorial influences

These conventions adapt the [approved plan](PLAN.md) §§4–8 and its §11 bibliography. The following links credit the original guidance via that bibliography.

- Google’s [tone guide](https://developers.google.com/style/tone), [abbreviations](https://developers.google.com/style/abbreviations), [clear sentences](https://developers.google.com/tech-writing/one/clear-sentences) and [self-editing](https://developers.google.com/tech-writing/two/editing) inform the voice, first-use rules and separate reading passes.
- The [Microsoft Writing Style Guide](https://learn.microsoft.com/en-us/style-guide/brand-voice-above-all-simple-human) informs direct, approachable instructions.
- GitLab’s [language guidelines](https://docs.gitlab.com/development/documentation/styleguide/language/) and [documentation workflow](https://docs.gitlab.com/development/documentation/workflow/) inform consistent naming and review responsibilities.
- [Write the Docs](https://www.writethedocs.org/guide/writing/style-guides/) informs the project-specific conventions and worked edits.
