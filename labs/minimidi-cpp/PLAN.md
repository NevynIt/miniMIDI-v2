# miniMIDI C++ Library and Interactive Developer Documentation

**Permanent location:** `labs/minimidi-cpp/PLAN.md`
**Status:** Approved through the L13 review checkpoint
**Predecessor:** Contract Design and Validation campaign
**Proposed Labs address:** `/minimidi/cpp/`

## 1. Vision and motivation

The Contract Design campaign established twelve C++ contracts covering the architecture of miniMIDI, supported by independent reviews, executable examples and five offline validation experiments.

The next step is to turn these individual contracts into a coherent, maintained C++ library with documentation that people can genuinely enjoy reading, exploring and learning from.

A developer should be able to arrive at the documentation without knowing anything about the preceding research and understand how to build a musical application.

A musician interested in programming should be able to explore the system through sound, diagrams and interactive experiments before encountering the more demanding aspects of embedded C++.

An experienced firmware engineer should be able to find precise information about memory consumption, ownership, scheduling, execution guarantees and implementation constraints.

All three audiences should be able to use the same documentation.

### Guiding principles

1. **Human understanding comes first.** Technical correctness and readability are equally important.
2. **The library is the authoritative implementation.** Documentation, examples and diagrams must remain synchronized with it.
3. **Examples demonstrate the architecture.** They must never compensate for missing library functionality.
4. **Musical examples should be audible.** Where an operation produces sound, readers should be able to hear it.
5. **Complexity should be discoverable progressively.** Readers should be able to choose how deeply they explore a subject.
6. **Every architectural restriction deserves an explanation.**
7. **Previous research remains available.** Preserve its history, evidence, decisions and attribution.
8. **Credit the work of others.** Acknowledge external documentation, software, research and design influences throughout the project.

---

## 2. Establish the maintained C++ library

Create a dedicated `minimidi-cpp` lab, independent of the historical Contract Design campaign.

Import the approved contracts once, including the revised D03R and D04R versions. Preserve the predecessors unchanged.

The integrated headers become the maintained C++ library for subsequent development.

### Proposed organization

```text
minimidi-cpp/
├── README.md
├── PLAN.md
├── WORKFLOW.md
├── STYLE.md
├── REFERENCES.md
├── CREDITS.md
├── CMakeLists.txt
├── include/
│   └── minimidi/
│       ├── minimidi.hpp
│       ├── windows.hpp
│       ├── midi.hpp
│       ├── processing.hpp
│       ├── calls.hpp
│       ├── hal.hpp
│       ├── scheduling.hpp
│       ├── storage.hpp
│       ├── interaction.hpp
│       ├── scripting.hpp
│       ├── native.hpp
│       ├── planning.hpp
│       └── distributed.hpp
├── examples/
├── tests/
├── documentation/
│   ├── guides/
│   ├── tutorials/
│   ├── cookbook/
│   ├── glossary/
│   └── architecture/
├── tools/
└── web/
```

### Header mapping

| Origin | Maintained header | Responsibility |
|---|---|---|
| D01 | `windows.hpp` | PCM blocks, shared windows and history |
| D02 | `midi.hpp` | MIDI messages, events, windows and endpoints |
| D03R | `processing.hpp` | Processing jobs, resources and voices |
| D04R | `calls.hpp` | Callable libraries and deferred operations |
| D05 | `hal.hpp` | Hardware abstraction and asynchronous operations |
| D06 | `scheduling.hpp` | Execution schedules and timing |
| D07 | `storage.hpp` | Streaming and storage |
| D08 | `interaction.hpp` | Controls and shared state |
| D09 | `scripting.hpp` | Lua execution and suspension |
| D10 | `native.hpp` | Native modules and installation |
| D11 | `planning.hpp` | Configuration and resource planning |
| D12 | `distributed.hpp` | Distributed processing and deployment |
| — | `minimidi.hpp` | Optional umbrella header |

### Integration requirements

- Replace experiment-relative includes with named library includes.
- Preserve existing qualified namespaces and C++17 compatibility.
- Retain inline operations, constexpr behavior and memory guarantees.
- Make every header independently includable.
- Provide a header-only CMake target named `miniMIDI::miniMIDI`.
- Provide a downloadable library archive and starter project.
- Record the original commit and contract revision for every imported header.
- Keep examples, hardware adapters and documentation tooling outside the public headers.
- Introduce no compatibility wrappers for historical experiment paths.

Developers should be able to write:

```cpp
#include <minimidi/windows.hpp>
#include <minimidi/midi.hpp>
#include <minimidi/processing.hpp>
```

Or:

```cpp
#include <minimidi/minimidi.hpp>
```

The initial integration may change includes, file organization and documentation comments. Changes to executable semantics require separate architectural justification and review.

---

## 3. Documentation architecture

### Why we are doing this

Automatically generated C++ references are useful when a developer already knows what to look for. They rarely explain how a complete system fits together.

The miniMIDI documentation should support both discovery and reference.

A reader should be able to begin with a musical problem, discover the relevant classes, understand their behavior, inspect the implementation and download a working example without leaving the documentation website.

### Main navigation

| Section | Purpose |
|---|---|
| Getting Started | Build and play a first instrument |
| Concepts | Understand how miniMIDI works |
| Library Headers | Browse declarations grouped by file |
| API Reference | Search all types, functions and members |
| Architecture | Explore dependencies and execution models |
| Tutorials | Learn through guided projects |
| Cookbook | Find practical solutions to specific problems |
| Playground | Experiment with compiled musical examples |
| Glossary | Understand terminology in context |
| Research | Inspect architectural decisions and validation evidence |
| Downloads | Obtain headers, examples and starter projects |
| Credits | Discover sources, influences and contributors |

### Proposed desktop layout

```text
┌───────────────────────────────────────────────────────────────┐
│ miniMIDI C++        Search classes, methods, concepts...      │
├─────────────────┬───────────────────────────┬─────────────────┤
│ Getting started │ Track<Window,Slots,Future>│ On this page    │
│ Concepts        │                           │                 │
│ Architecture    │ Description               │ Overview        │
│                 │                           │ Parameters      │
│ Headers         │ Interactive experiment    │ Constraints     │
│ ▼ windows.hpp   │                           │ Constructors    │
│   Pcm           │  ▶  ■  ▂▅▇▃▂▅▇▃           │ Methods         │
│   Track         │                           │ Members         │
│   Block         │ Template parameters       │ Memory          │
│ ▶ midi.hpp      │                           │ Dependencies    │
│ ▶ processing.hpp│ Member functions          │ Examples        │
│                 │                           │ Source          │
│ Tutorials       │ Annotated C++ source      │ Research        │
│ Cookbook        │                           │                 │
└─────────────────┴───────────────────────────┴─────────────────┘
```

Provide collapsible navigation on mobile and tablet devices.

Every declaration receives a stable address that can be bookmarked and shared. Search covers qualified names, methods, concepts, template parameters, glossary entries and examples.

The top-left miniMIDI symbol and wordmark link back to the Labs homepage.

---

## 4. Progressive disclosure

Documentation should accommodate different levels of experience without maintaining multiple independent versions.

Each substantial topic follows this progression.

| Level | Reader's question | Content |
|---|---|---|
| Understand | What does this do? | Plain-language explanation |
| Try | What happens when I use it? | Interactive demonstration |
| Use | How do I write the code? | Working C++ example |
| Reference | What exactly is available? | Complete API |
| Implementation | How does it work internally? | Algorithms, memory and performance |
| Research | Why was it designed this way? | Decisions, experiments and evidence |

The introductory explanation must remain useful without opening the implementation details.

The advanced information must remain directly accessible to experienced developers.

---

## 5. Complete API documentation

### Documentation coverage

Document every library-owned declaration, including:

- Namespaces.
- Classes and structures.
- Class templates.
- Nested types.
- Constructors and destructors.
- Public, protected and private members.
- Methods and overloads.
- Free functions.
- Enumerations and individual enumerators.
- Constants.
- Type aliases.
- Template parameters and specializations.
- Compile-time restrictions.
- Deleted or intentionally unavailable operations.

Private implementation details appear in a clearly identified section so readers can distinguish them from supported public operations.

### Class reference structure

Every substantial class page includes:

1. Purpose.
2. Typical musical use cases.
3. Required include.
4. Namespace.
5. Exact C++ declaration.
6. Minimal construction example.
7. Interactive demonstration.
8. Template parameters.
9. Constructors and initialization.
10. Methods and member variables.
11. Ownership and lifetime.
12. Planner responsibilities.
13. Runtime behavior.
14. Failure conditions and recovery.
15. Memory requirements.
16. Performance characteristics.
17. Dependencies and consumers.
18. Related classes.
19. Annotated source.
20. Architectural rationale and historical references.

Avoid empty sections and repetitive boilerplate where a topic does not apply.

### Example of the expected template documentation

Consider the existing declaration:

```cpp
template<class Window, std::size_t Slots, std::size_t Future>
class Track;
```

The documentation should begin by explaining what a track does.

> A `Track` stores a sequence of blocks. You can use it to inspect recent audio, modify the current block or prepare audio that will play later.
>
> The track reuses a fixed amount of memory. As playback advances, it makes old storage available for new blocks.

Then explain each template parameter individually.

| Parameter | Meaning | Constraints |
|---|---|---|
| `Window` | The type of data stored in each block | Trivial, copy-assignable and a multiple of 64 bytes |
| `Slots` | How many blocks the track can store | Nonzero power of two within the declared integer limit |
| `Future` | How many blocks can be prepared ahead of playback | Must be smaller than `Slots` |

Provide a working declaration:

```cpp
#include <minimidi/windows.hpp>

using namespace minimidi;

Pcm storage[8]{};
Track<Pcm, 8, 2> track;

const bool ready = track.prepare(storage);
```

Explain the result with an interactive visualization.

```text
       History                 Now       Future
 ┌────┬────┬────┬────┬────┐  ┌────┐  ┌────┬────┐
 │ -5 │ -4 │ -3 │ -2 │ -1 │  │  0 │  │ +1 │ +2 │
 └────┴────┴────┴────┴────┘  └────┘  └────┴────┘
```

Readers can change the number of slots and future blocks, advance playback and observe how storage is reused.

The example explains that eight PCM blocks occupy 512 bytes, plus the separate `Track` object.

Invalid configurations should explain the violated constraint and demonstrate an appropriate correction.

### Method documentation

Each method receives an individually addressable entry showing:

- Exact signature.
- Purpose.
- Parameters, including units and permissible ranges.
- Preconditions.
- Return value.
- Side effects.
- Ownership implications.
- Lifetime of returned references and pointers.
- Execution context.
- Failure behavior.
- Example usage.
- Related methods.

Explain relevant C++ concepts through linked glossary definitions.

---

## 6. Editorial language and writing standards

### Editorial objective

> Write as an experienced musician and engineer explaining the system to another curious musician and engineer, sitting together at the same desk.

Assume intelligence. Avoid assuming familiarity with internal project terminology.

Create a permanent `STYLE.md` based on the editorial principles of Google, Microsoft, GitLab and the technical writing community, adapted to miniMIDI.

### Language rules

- Write complete, understandable sentences.
- Introduce purpose before mechanism.
- Prefer concrete examples to abstract descriptions.
- Explain unfamiliar concepts before relying on them.
- Use active voice when it clarifies responsibility.
- Address the reader directly where appropriate.
- Prefer precise verbs and familiar vocabulary.
- Avoid invented terminology and unnecessary compound nouns.
- Expand abbreviations when first introduced.
- Avoid unnecessary adjectives and promotional language.
- Avoid words such as *simply*, *obviously* and *trivially* when explaining a task.
- Keep internal experiment numbers out of introductory explanations.
- Use consistent names for the same concept.
- Explain why restrictions exist whenever the reason is known.
- Keep paragraphs focused on one idea.
- Avoid compressing explanations merely to make them shorter.

### Technical accuracy rules

- Preserve distinctions between *must*, *should*, *may* and *can*.
- Preserve units, numerical limits and ownership requirements.
- Distinguish compile-time restrictions from runtime restrictions.
- Distinguish measured results from projected performance.
- Explain what happens when an operation fails.
- Never introduce unsupported technical claims.
- Never invent architectural rationale.
- Preserve terminology where substituting a common synonym would change its meaning.

### Editorial examples

**Original**

> A deferral keeps the same turn for next time.

**Preferred**

> If there isn't enough time to run the next background task, the scheduler leaves it at the front of the queue. It will try that same task again after the next audio block.

**Original**

> Transfer complete values with an agreed effective time.

**Preferred**

> When one processor sends data to another, it also specifies which audio block should use that data. This allows both processors to agree on when a change takes effect, even if the data arrives early.

**Original**

> `Slots` defines the power-of-two bounded storage extent for the window specialization.

**Preferred**

> `Slots` determines how many blocks the track can store.
>
> For example, with eight slots, the track can hold eight blocks of audio at once. Some of those blocks can contain past audio, while others can be reserved for audio that will play later.
>
> The number of slots must be a power of two, such as 2, 4, 8 or 16. This allows the implementation to calculate storage positions efficiently.

These examples establish the intended tone for the entire project. The technical owner must verify the meaning of each edited explanation against the relevant implementation.

---

## 7. Mandatory editorial workflow

Introduce a permanent, independent **Technical Editor** agent.

Its purpose is to make the documentation easier to understand while preserving the original technical meaning.

Every newly authored or substantially modified text requires at least one editorial pass.

This includes:

- Header documentation comments.
- Class and method descriptions.
- Tutorials.
- Example explanations.
- Glossary definitions.
- Diagram captions.
- Interactive demonstration instructions.
- User-facing error messages.
- Architectural explanations.
- Documentation navigation and interface text.

### Review process

```text
        Technical author
               │
               ▼
       Original explanation
               │
               ▼
        Technical Editor
               │
               ▼
        Edited explanation
               │
               ▼
      Semantic verification
               │
               ▼
           Publication
```

The editor may reorganize explanations, clarify sentences, remove unnecessary jargon, expand abbreviations and improve consistency.

The editor cannot independently change:

- Executable code.
- Public declarations.
- Technical requirements.
- Numerical limits.
- Architectural decisions.
- Resource guarantees.
- The intended behavior of an example.

When an explanation is difficult to understand because the underlying specification is ambiguous, the editor raises a question for the technical owner.

The technical owner reviews the editorial changes for semantic accuracy.

### Editorial acceptance

A document is ready for publication when:

- A reader can identify its purpose without prior research.
- The explanation is understandable without internal project knowledge.
- Technical terminology is explained or linked.
- Pronouns and references have unambiguous meanings.
- The text distinguishes requirements from recommendations.
- Technical meaning remains consistent with the source.
- The document has completed its recorded editorial pass.

Automated checks may identify undefined abbreviations, inconsistent terminology, broken links and unusually complex sentences. Readability scores provide guidance without deciding acceptance automatically.

---

## 8. Interactive glossary

### Motivation

Understanding one concept should not require opening five unrelated documentation pages.

The glossary should help readers learn unfamiliar terminology while remaining focused on the subject they are reading.

Use the existing miniMIDI domain glossaries as the starting point. Preserve meaningful distinctions between terms used in different contexts.

### Glossary organization

| Category | Examples |
|---|---|
| Musical concepts | Voice, note, velocity, sustain, polyphony |
| Audio engineering | Sample, frame, block, clipping, latency |
| MIDI | Message, event, channel, cable, CC, SysEx |
| Architecture | Processing job, planner, runtime, route |
| Scheduling | Deadline, round-robin, processing budget |
| Memory | Buffer, window, alignment, ownership, lifetime |
| Hardware | DMA, TDM, SPI, PIO, SRAM, PSRAM |
| C++ | Template, specialization, `constexpr`, `noexcept`, RAII |
| Distributed processing | Node, worker, lead time, deployment |
| Validation | Golden trace, replay, fixture, conformance |

Each glossary entry includes:

- Stable identifier.
- Preferred name.
- Short definition.
- Extended explanation.
- Alternative names and abbreviations.
- Relevant context.
- Musical or programming example.
- Related concepts.
- Relevant library declarations.
- Interactive demonstrations where useful.
- Supporting references.

Maintain these entries as shared structured documentation data. Generate both the glossary pages and inline previews from the same definitions.

### Wikipedia-style previews

A reader might encounter this sentence:

> The **scheduler** executes each **processing job** once per **audio block**. Remaining time can be used to service **round-robin jobs**.

Hovering over or tapping *audio block* opens a preview.

```text
┌──────────────────────────────────────────┐
│ Audio block                          ×   │
│                                          │
│ A small group of consecutive audio       │
│ frames that miniMIDI processes together. │
│                                          │
│ At 48 kHz, our standard block of         │
│ 32 frames represents approximately       │
│ 0.67 milliseconds of audio.              │
│                                          │
│ ▂▃▅▆▇▆▄▂▁▂▄▆▇▅▃▂▂▃▅▆▇▆▄▂▁▂▄▆▇▅▃▂       │
│                                          │
│ Related concepts                         │
│ Frame · Sample · Sample rate             │
│                                          │
│ Read full explanation →                 │
└──────────────────────────────────────────┘
```

### Interaction requirements

- Open previews with mouse hover, keyboard focus or touch.
- Allow readers to move into the preview and follow links.
- Dismiss through Escape, a close button or an outside tap.
- Preserve reading position.
- Provide an option to disable automatic previews.
- Highlight the first relevant occurrence in each section.
- Avoid modifying code snippets or identifiers automatically.
- Use explicit context to resolve ambiguous terms.
- Avoid recursive popup chains.

Use accessible popovers for interactive content, following W3C guidance.

The full glossary remains independently searchable and browsable.

---

## 9. Documentation generation and synchronization

### Technical approach

Use a hybrid documentation system combining generated reference material with human-edited explanations.

| Component | Responsibility |
|---|---|
| Doxygen XML | Extract documented declarations and source relationships |
| Clang AST | Independently inventory declarations and check coverage |
| Python | Assemble the documentation model, cross-references and validation reports |
| Markdown | Maintain tutorials, conceptual explanations and guides |
| Structured glossary data | Maintain definitions, aliases and context-specific meanings |
| Static HTML, CSS and JavaScript | Deliver the interactive documentation |
| Emscripten | Compile real C++ examples for browser execution |

Use Doxygen-compatible documentation comments alongside maintained declarations.

Derive signatures, qualifiers, parameter names and source locations from C++ automatically. Never maintain separate hand-written copies of signatures as authoritative documentation.

Build a common documentation model linking:

```text
Header
  └── Declaration
       ├── Template parameters
       ├── Members and operations
       ├── Dependencies
       ├── Explanations
       ├── Glossary terms
       ├── Examples
       ├── Tests
       └── Research and references
```

Generate interactive diagrams for header dependencies, type relationships and execution flow.

Distinguish automatically extracted relationships from manually authored architectural explanations.

### Automated quality checks

The documentation build should detect:

- Undocumented public declarations.
- Missing template parameter descriptions.
- Missing method parameter descriptions.
- Unexplained return values where applicable.
- Stale or invalid example references.
- Broken internal links.
- Invalid glossary references.
- Duplicate or conflicting terminology.
- Missing editorial approvals.
- Missing source attribution.
- Differences between documented and compiled examples.

---

## 10. Executable musical documentation

Every header receives a meaningful interactive demonstration that exercises the actual maintained library.

| Header | Interactive demonstration |
|---|---|
| Windows | History, lookahead and audible delay |
| MIDI | Keyboard, event stream, routing and overflow |
| Processing | Polyphony, voice allocation and stealing |
| Calls | Immediate and deferred requests |
| HAL | Simulated controls and asynchronous completion |
| Scheduling | Execution timeline and missed deadlines |
| Storage | Streaming, buffer occupancy and simulated stalls |
| Interaction | Shared controls and conflicting edits |
| Scripting | Cooperative execution and suspension |
| Native | Module loading and resource admission |
| Planning | Interactive graph and resource allocation |
| Distributed | Two-node processing, latency and recovery |

Each demonstration includes applicable controls for:

- Playback.
- Pause and stop.
- Mute and volume.
- Reset.
- Parameter changes.
- Live state inspection.
- Event traces.
- Source inspection.
- Downloading the complete example.

Browser audio starts only after deliberate user interaction.

Parameters should affect the real compiled example. Clearly identify simulations and modeled hardware behavior.

Reuse the existing independent Consumer Engineer examples wherever possible.

### Integrated showcase

Port the completed V08 composition to the maintained library.

Demonstrate:

- Shared audio windows.
- MIDI processing.
- Multiple voice contexts.
- Callable processing.
- Background services.
- Storage prefetch.
- Distributed execution.
- Circuit Tracks and Rhythm profiles.
- Sample replacement and missing-sample behavior.
- Musical continuity during simulated failures.

The existing V08 validation evidence becomes the regression baseline.

Arbitrary in-browser C++ compilation remains a potential future experiment.

---

## 11. Credits, references and provenance

### Why attribution matters

miniMIDI builds on existing research, software, documentation practices and the work of other people.

Acknowledging those contributions is part of the project's engineering culture. Readers should be able to investigate the sources that influenced a design, understand what was reused and distinguish original work from external contributions.

### Required attribution

Maintain a shared reference registry recording:

- Source title.
- Author or organization.
- Original URL.
- Relevant version or revision, when applicable.
- Date consulted.
- Nature of the contribution.
- License and redistribution conditions, when applicable.
- Any modifications to reused material.
- Documentation pages or examples that use the source.

Generate the project's references and credits pages from this registry.

Include contextual acknowledgements alongside the relevant explanations, examples and diagrams. A global credits page complements these local references.

Distinguish between design inspiration, technical reference, reused source code, adapted material and redistributed assets.

Retain copyright notices and license obligations. Check redistribution rights before including third-party code, text, graphics, audio, patches or other assets.

The existing miniMIDI MIT license remains in place for project-owned material. Third-party material retains its applicable licensing conditions.

### Founding references

The following sources form the initial bibliography for the plan, editorial guide and documentation website.

#### Documentation design and organization

| Source | Contribution |
|---|---|
| [Qt — QList class reference](https://doc.qt.io/qt-6/qlist.html) | Class organization, member lists and cross-references |
| [NumPy — reshape reference](https://numpy.org/doc/stable/reference/generated/numpy.reshape.html) | Parameter documentation, return values and worked examples |
| [Django documentation](https://docs.djangoproject.com/en/stable/) | Separation of tutorials, conceptual material, how-to guides and reference documentation |
| [Python standard library](https://docs.python.org/3/library/index.html) | Browsable API organization |
| [Python glossary](https://docs.python.org/3/glossary.html) | Linked technical terminology |
| [MediaWiki Page Previews](https://www.mediawiki.org/wiki/Page_Previews) | Contextual explanations without interrupting reading |

#### Editorial standards

| Source | Contribution |
|---|---|
| [Google Developer Documentation Style Guide](https://developers.google.com/style/tone) | Clear, conversational and respectful developer documentation |
| [Google — Abbreviations](https://developers.google.com/style/abbreviations) | Consistent introduction and use of abbreviations |
| [Google Technical Writing — Clear sentences](https://developers.google.com/tech-writing/one/clear-sentences) | Precise verbs, concrete subjects and readable explanations |
| [Google Technical Writing — Self-editing](https://developers.google.com/tech-writing/two/editing) | Editorial review techniques |
| [Microsoft Writing Style Guide](https://learn.microsoft.com/en-us/style-guide/brand-voice-above-all-simple-human) | Approachable, human-centered language |
| [GitLab Documentation Workflow](https://docs.gitlab.com/development/documentation/workflow/) | Editorial responsibilities and technical verification |
| [GitLab Language Guidelines](https://docs.gitlab.com/development/documentation/styleguide/language/) | Consistent technical language |
| [Write the Docs — Style Guides](https://www.writethedocs.org/guide/writing/style-guides/) | Project-specific editorial conventions |

#### Accessibility and implementation

| Source | Contribution |
|---|---|
| [W3C — Content on Hover or Focus](https://www.w3.org/WAI/WCAG22/Understanding/content-on-hover-or-focus.html) | Accessible preview behavior |
| [W3C — Tooltip Pattern](https://www.w3.org/WAI/ARIA/apg/patterns/tooltip/) | Distinction between informational tooltips and interactive previews |
| [Doxygen customization and XML output](https://www.doxygen.nl/manual/customize.html) | Structured C++ documentation extraction |
| [Clang documentation](https://clang.llvm.org/docs/) | Proposed independent C++ declaration analysis |
| [Emscripten documentation](https://emscripten.org/docs/) | Browser compilation and executable examples |

#### Community discussions

- [C++ community discussion on library documentation](https://www.reddit.com/r/cpp/comments/15yw0pv/)
- [Hacker News discussion on examples of good documentation](https://news.ycombinator.com/item?id=33682599)

These discussions influenced the initial selection of documentation examples. They provide community perspectives rather than a quantitative ranking.

#### Existing miniMIDI research

The permanent bibliography must also include:

- Contract Design D01–D12.
- Revised D03R and D04R contracts.
- Independent Consumer Engineer contributions.
- Planner and Runtime reviews.
- The R470 module coverage audit.
- V01–V04 and V08 experiments.
- Relevant preceding firmware and Circuit interoperability research.
- Existing domain glossaries and architectural decisions.
- One miniMIDI Experience requirements.
- External sources and contributors already credited in reused experiments.

Each reference should link to the specific original artifact wherever possible.

---

## 12. Permanent agent responsibilities

Use the existing ledger, scheduler and watchdog infrastructure.

Maintain five explicit roles, using Astra low and a maximum of four concurrently active agents.

| Agent | Responsibilities |
|---|---|
| **Library Architect** | Header integration, semantics, dependencies and technical decisions |
| **Documentation Engineer** | Documentation generation, navigation, diagrams and initial explanations |
| **Consumer Engineer** | Independent examples, tutorials, demonstrations and WASM integration |
| **Technical Editor** | Readability, terminology, consistency and editorial quality |
| **Independent Reviewer** | Technical accuracy, API generality, executable evidence and documentation coverage |

The coordinator manages dependencies, assignments, acceptance and publication.

### Independence requirements

- The Consumer Engineer must demonstrate the existing API without introducing example-specific requirements into the library.
- The Technical Editor must preserve technical semantics.
- The Independent Reviewer must verify the edited material against the implementation.
- Technical changes arising from documentation work require a separate recorded decision.
- Continue applying the five established contract acceptance tests whenever an API change is proposed.

The documentation campaign should reuse accepted engineering evidence while adding independent editorial and usability verification.

---

## 13. Implementation rounds

### Phase A — Foundation

| Round | Deliverable | Owner | Dependencies |
|---|---|---|---|
| L01 | Integrated named headers, provenance and CMake package | Architect | Approved contracts |
| L02 | Editorial style guide, terminology policy and review checklist | Technical Editor | Existing research |
| L03 | API extraction, documentation model and coverage tooling | Documentation Engineer | L01 |
| L04 | Independent migration of existing compiled examples | Consumer Engineer | L01 |
| L05 | Initial bibliography, credits registry and license inventory | Independent Reviewer | Existing research |
| L06 | Shared glossary, context resolution and preview data | Technical Editor | L01, L02 |
| L07 | Documentation website, navigation, search and interactive previews | Documentation Engineer | L03, L06 |
| L08 | Integrated library regression checks against approved evidence | Independent Reviewer | L01, L04 |

Independent foundation work may proceed in parallel.

### Phase B — Complete pilot

Use `windows.hpp` as the first fully documented header.

It contains enough variety to exercise templates, memory management, lifetime, compile-time restrictions, musical applications and interactive visualization without requiring the entire system.

| Round | Deliverable | Owner | Dependencies |
|---|---|---|---|
| L09 | Complete Windows API documentation and class pages | Documentation Engineer | L07 |
| L10 | Interactive history, lookahead and delay examples | Consumer Engineer | L04 |
| L11 | Mandatory editorial pass over the complete pilot | Technical Editor | L09, L10 |
| L12 | Technical validation, accessibility and independent usability review | Independent Reviewer | L05, L08, L11 |
| L13 | Local pilot publication and acceptance checkpoint | Coordinator | L12 |

### Mandatory checkpoint for Jill

Pause after L13.

The pilot must allow Jill to inspect:

- The integrated named header.
- The quality of the introductory explanations.
- Complete class and method documentation.
- Template parameter explanations.
- Interactive glossary previews.
- Navigation and search.
- Working audio and visual demonstrations.
- Memory and resource explanations.
- Mobile usability.
- Source downloads.
- Credits and references.

Use this feedback to establish the desired standard before generating the remaining documentation.

### Phase C — Complete library documentation

After pilot approval, document the remaining eleven headers.

| Package | Header |
|---|---|
| L14 | `midi.hpp` |
| L15 | `processing.hpp` |
| L16 | `calls.hpp` |
| L17 | `hal.hpp` |
| L18 | `scheduling.hpp` |
| L19 | `storage.hpp` |
| L20 | `interaction.hpp` |
| L21 | `scripting.hpp` |
| L22 | `native.hpp` |
| L23 | `planning.hpp` |
| L24 | `distributed.hpp` |

Each package expands into individually tracked ledger stages:

| Stage | Responsibility |
|---|---|
| A | Technical inventory and semantic explanations |
| B | Independent executable examples |
| C | Documentation assembly and glossary integration |
| D | Mandatory editorial review |
| E | Independent technical verification |
| F | Local publication and acceptance |

Stages A and B may run concurrently. Stage C joins them. Stages D, E and F proceed in order.

Different packages may overlap where existing dependencies allow. Technical reviews must use the exact edited revision.

### Phase D — Complete developer experience

| Round | Deliverable |
|---|---|
| L25 | Architecture explorer and dependency diagrams |
| L26 | Getting Started tutorials |
| L27 | Musical and engineering cookbook |
| L28 | Integrated V08 musical showcase |
| L29 | Complete glossary and terminology consistency audit |
| L30 | Cross-library editorial review |
| L31 | Attribution, licensing and provenance audit |
| L32 | API coverage, compilation, accessibility and regression verification |
| L33 | Downloadable package, starter project and final local publication |

All new text generated during Phase D follows the same mandatory editorial and technical verification process.

L30 provides an additional review of consistency across the complete library.

---

## 14. Acceptance criteria

### Library

- All twelve named headers compile independently.
- All headers compile together through the umbrella header.
- Include order does not introduce accidental dependencies.
- No historical experiment-relative includes remain.
- Existing public behavior and resource guarantees are preserved.
- V01–V04 and V08 regression evidence is reproduced against the integrated library.
- Examples compile using only the installed library and their declared dependencies.

### Documentation

- Every declaration is discoverable.
- Every template parameter has an explanation.
- Every public operation has an example or a direct link to one.
- Ownership, lifetime and failure behavior are documented.
- Dependencies and related declarations are navigable.
- Source links resolve to the documented revision.
- Every published text completes editorial review and technical verification.
- Every external contribution has appropriate attribution.

### Interactive experience

- Every header has a meaningful interactive demonstration.
- Musical examples produce audible output after explicit interaction.
- Playback controls, mute, stop and reset work as documented.
- Glossary previews work with mouse, keyboard and touch.
- Search, navigation and direct links work independently.
- Desktop, tablet and mobile layouts are verified.
- Examples operate through the actual compiled C++ implementation.
- Simulated behavior is clearly identified.

### Operational requirements

- Preserve the existing Contract Design campaign.
- Use Astra low for assigned agents.
- Maintain one owner per ledger stage.
- Respect the existing weekly allowance reserve.
- Publish to the local Labs tree as each package is accepted.
- Keep host synchronization independent.
- Do not use hardware, flash firmware or push externally.
- Stop at the pilot checkpoint for Jill's evaluation.

---

## 15. Expected result

At completion, miniMIDI will have a coherent C++ library, an interactive developer manual, a musical playground, a searchable glossary, a collection of working examples and a traceable history of the architectural decisions behind it.

A reader should be able to begin with a question such as *“How can I play three notes at the same time?”*, hear a working example, discover the relevant classes, understand the template parameters, inspect the memory requirements and download the complete program.

That is the standard against which the documentation should be judged.

