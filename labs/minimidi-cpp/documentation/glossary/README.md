# Shared glossary schema

Use one UTF-8 JSON array of records in `entries.json` for search, previews and full pages. Each record describes one meaning. Start from the domain glossaries and retain their original wording in the source files. Credit each source and record any adaptation. Apply the [editorial checklist](../../STYLE.md) to definitions and examples.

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

Illustrative record only, based on the [Windows contract](../../../contract-design/web/D01/contract.hpp). See [the shared entries](entries.json) for both senses and the current source references.

```json
[
  {
    "id": "audio-block",
    "name": "block",
    "context": "audio",
    "aliases": ["audio block"],
    "preview": "A block spans 32 consecutive audio frames in miniMIDI.",
    "explanation": "A track lets you read audio relative to the current block. The C++ type Block identifies the interval by number.",
    "examples": ["Count frames from zero. Frame 31 ends the first block and frame 32 starts the next one."],
    "related": ["cpp-block-index"],
    "apis": ["minimidi::Block"],
    "demos": [],
    "references": [
      {
        "source": "labs/contract-design/web/D01/contract.hpp",
        "locator": "Git blob 332f4132941b172078ff69cf3c13d1bfad3b19d7, lines 17–18 and 55–60",
        "credit": "miniMIDI Contract Design, paraphrased block indexing and relative reads"
      }
    ]
  }
]
```

## Resolution and checks

1. Validate field types and cardinalities. Index names and aliases after Unicode NFC normalization, case folding and collapsing whitespace. Reject repeated keys within a context, including alias collisions. Preserve original display text.
2. Prefer an explicit entry ID. Otherwise match complete terms in prose using the declared section context. For example, “block” in audio can resolve to `audio-block`, while a C++ discussion of the index can explicitly select `cpp-block-index`. Without context link only a unique sense. Report ambiguous matches for author selection. Show all senses with context in search.
3. Validate every explicit link, related ID, declaration, demo, source and locator against the candidate revision and its pinned inputs. Report the entry and field on failure. Block publication on dangling or ambiguous explicit references.
4. Link only the first relevant occurrence per section. Skip code, identifiers and existing links. Keep full entries searchable and browsable with previews off.

## Preview behavior

Following the [plan](../../PLAN.md) §8, use an interactive popover for links. Open on hover, focus or touch. Keep it open while the reader moves into it and allow keyboard navigation. Provide Escape, a close button and outside tap dismissal. Preserve reading position and restore focus to the trigger on keyboard dismissal. Allow automatic previews to be disabled. Never open nested previews.

[Python’s glossary](https://docs.python.org/3/glossary.html) informs linked definitions and [MediaWiki Page Previews](https://www.mediawiki.org/wiki/Page_Previews) informs reading in place. The plan cites W3C guidance on [hover and focus](https://www.w3.org/WAI/WCAG22/Understanding/content-on-hover-or-focus.html) and [tooltips](https://www.w3.org/WAI/ARIA/apg/patterns/tooltip/) for persistence, dismissal and the distinction between explanatory text and interactive content.
