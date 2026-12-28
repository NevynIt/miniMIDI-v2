# Shared glossary schema

Use one UTF-8 JSON array of records in `entries.json` for search, previews and full pages. Each record describes one meaning. Start from the domain glossaries and retain their original wording in the source files. Credit each source and record any adaptation. Apply the [developmental editing guide](../../STYLE.md) to definitions and examples.

## Write for someone who arrived through a link

Start with the exact sentence that needs the term. In “the track keeps the last five blocks”, the reader needs to know what can be recovered. The preview should say that earlier audio can be read again. Save the arithmetic for the full entry. The main sentence must still work when previews are off.

Read the proposed entry three times, each time revealing a little more.

1. **Title and preview.** Give the reader an object or action they can picture. “A borrow lends a window for reading” leaves the permission unclear. “A borrow lets someone else read a block while you keep reading it too” explains what both readers can do.
2. **Explanation.** State limits beside the action. Explain what happens if a call fails before introducing the next operation. Distinguish the time a sound belongs to from the place its samples occupy.
3. **Example and links.** Change one thing and describe what changes as a result. Track a single click as the current block advances. Keep related terms optional. Follow each link to check its sense and verify each restriction against the cited source.

Use plain text in the data. The renderer escapes markup. Keep literal C++ spellings intact and use a keyboard minus in expressions such as `read(-1)`. Preserve citation locators and credit when changing prose. If you add a claim, check that its source supports it.

## Replay a private rendering

From the library root with the pilot environment, Chromium and Node Playwright available, run

```sh
source /tmp/minimidi-cpp/env
bash documentation/glossary/replay.sh
```

The script compiles the worked lesson in STYLE.md twice, runs the normal site generator with the final HTML redirected into a temporary directory, and opens it in Chromium. It checks every definition and example, keyboard and touch previews, destinations and horizontal fit. Set `READ_ENTRIES=1` to print the rendered entries in the terminal. The test uses the pilot’s current markup and installed dependencies. Revisit its selectors when the layout changes. It cannot judge whether someone understood a definition.

## Record contract

All fields are required. Strings are trimmed, nonempty plain text. Lists contain unique strings unless otherwise specified. Reject unknown fields and duplicate keys. Empty lists are allowed except where a minimum is given.

| Field | Type and rule |
|---|---|
| `id` | Globally unique string matching `^[a-z][a-z0-9]*(-[a-z0-9]+)*$`. Use as the full page anchor. Keep it through renames and never recycle it. |
| `name` | Preferred display string with canonical capitalization. |
| `context` | One stable domain string from the list below. Split different meanings into separate records. |
| `aliases` | List of alternative spellings, synonyms and abbreviations for this sense only. |
| `preview` | Short definition in one self-contained sentence. Render with the name, context and a link to the full entry. |
| `explanation` | Extended explanation string covering purpose, boundaries and relevant distinctions. |
| `examples` | At least one musical or programming example string with an observable result. |
| `related` | List of other glossary IDs. Exclude self-links. |
| `apis` | List of exact qualified declaration names in the generated inventory. For overloads use the inventory's unique declaration ID. |
| `demos` | List of interactive example IDs from the example catalog where useful. |
| `references` | At least one object containing exactly three strings. `source` is a registry key or repository-root path, `locator` identifies the revision and section, and `credit` names the contributor and describes reuse or adaptation. |

Use `music`, `audio`, `midi`, `architecture`, `scheduling`, `memory`, `hardware`, `cpp`, `distributed` or `validation` for context. Document additions here before use.

For a complete record, see the first entry in [entries.json](entries.json). Compare `audio-block` with `cpp-block-index`. The first describes a span of sound, the second the number used to identify it. Both draw on the [Windows contract](../../../contract-design/web/D01/contract.hpp). Keep those source references with the entries.

## Resolution and checks

1. Validate field types and cardinalities. Index names and aliases after Unicode NFC normalization, case folding and collapsing whitespace. Reject repeated keys within a context, including alias collisions. Preserve original display text.
2. Prefer an explicit entry ID. Otherwise match complete terms in prose using the declared section context. For example, “block” in audio can resolve to `audio-block`, while a C++ discussion of the index can explicitly select `cpp-block-index`. Without context link only a unique sense. Report ambiguous matches for author selection. Show all senses with context in search.
3. Validate every explicit link, related ID, declaration, demo, source and locator against the candidate revision and its pinned inputs. Report the entry and field on failure. Block publication on dangling or ambiguous explicit references.
4. Link only the first relevant occurrence per section. Skip code, identifiers and existing links. Keep full entries searchable and browsable with previews off.

## Preview behavior

Following the [plan](../../PLAN.md) §8, use an interactive popover for links. Open on hover, focus or touch. Keep it open while the reader moves into it and allow keyboard navigation. Provide Escape, a close button and outside tap dismissal. Preserve reading position and restore focus to the trigger on keyboard dismissal. Allow automatic previews to be disabled. Never open nested previews.

[Python’s glossary](https://docs.python.org/3/glossary.html) informs linked definitions and [MediaWiki Page Previews](https://www.mediawiki.org/wiki/Page_Previews) informs reading in place. The plan cites W3C guidance on [hover and focus](https://www.w3.org/WAI/WCAG22/Understanding/content-on-hover-or-focus.html) and [tooltips](https://www.w3.org/WAI/ARIA/apg/patterns/tooltip/) for persistence, dismissal and the distinction between explanatory text and interactive content.
