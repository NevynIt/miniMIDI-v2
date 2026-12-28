# Building the offline API index

From labs/minimidi-cpp with Python 3.11, Doxygen 1.9.4 and matching
libclang and Python clang bindings (tested with Debian 14.0.6), run

```sh
export LIBCLANG_FILE=libclang-14.so.1  # optional when bindings locate the library
python3 documentation/api.py /tmp/api.json
python3 documentation/test_api.py
```

Generate from a clean Git checkout for publication. The command replaces its
output file. Keep the JSON in the build directory. Doxygen XML is temporary.
The default run reports gaps and fails on parser errors. To require complete
documentation coverage for selected headers, append one or more
`--enforce minimidi/windows.hpp` options. This strict mode writes the inventory
before failing. It includes private declarations and static assertions, so
review parser gaps before enabling it. An empty header cannot pass it.
The test intentionally rejects two incomplete fixtures. Static assertions
omitted by Doxygen require a nonempty adjacent /// explanation. These
source records have null ref and remain in coverage.clangOnly. For deleted
operations with a single unnamed parameter, describe the unnamed parameter
in prose. Windows enforcement checks this text without inventing a name.

## Schema 1 for L07

- Use `revision` (Git HEAD) and `labs/minimidi-cpp/include/` plus the header
  key for source links. Each `headers` entry has a current byte SHA-256,
  direct local `includes`, `declarations` IDs and a nullable `origin` key into
  the original `provenance` records. Keep original credits and license links.
- Look up each ID in `declarations`. Use the entire opaque ID as a lookup
  key and URL-encode it for links. It combines the qualified name with a
  hash of Clang's USR to separate overloads. Assertions and friend clauses
  without a unique USR use qualified source text. Editing those clauses,
  renaming symbols or changing compiler versions can change IDs.
- Render `qualified`, `kind`, `signature`, `type`, `returns` and `access`
  as text. INVALID means Clang supplied no access classification.
  Use `parent` and `members` for containment and honor enclosing access.
  Filter `locations` by header for reopened namespaces. Definitions precede
  forward declarations. Source excerpts can include initializers.
  `dependencies` contains resolved local Clang reference edges, a partial
  graph that does not infer execution order or ownership.
- Ordered `templates` and `parameters` contain names and source spellings.
  `documentation` holds matching XML records with plain-text brief, detail,
  returns and name-indexed templates and parameters. Join by source file,
  line and name, using the enclosing enum for enumerators. Same-line
  overloads require disambiguation as described below. XML ref IDs are diagnostic only.
- `missing` lists xml, prose, returns and zero-based templates/i or
  parameters/i gaps. `coverage.missing` counts each category.
  `coverage.unmatchedXml` lists reverse gaps. Ordinary // comments remain
  in source and receive no Doxygen credit. Unnamed parameters need review.
  Link authored examples, tests, glossary and references by declaration ID
  in separate data. This inventory does not certify editorial approval.

The scan covers explicit declarations in all maintained .hpp files in
one C++17 translation unit, excluding function locals except static assertions.
Clang 14 exposes the two variable templates as unexposed declarations.
The fallback reads their simple comma-separated template lists and would
need extension for nested defaults. Generated signatures and XML text are
plain text and should be escaped in HTML.

## Keep each explanation with its declaration

A reader choosing the size of a track needs the meanings of Window, Slots
and Future. To find out whether a read can fail, open Track::read. Its
delta argument and null result belong there. A link from Track to read
does not make the class itself return a pointer.

The original extractor searched a compound with
`.//simplesect[@kind='return']`. A Doxygen class element also contains
member definitions. That query joined twelve descriptions into a single
Track result, including one for an operation that cannot be called.
Coverage stayed green because the check looked for missing text and
never tested where extra text appeared.

Start at the declaration's own briefdescription and detaileddescription.
Extract structured fields there before flattening the remaining prose.
Match parameter names separately against the declaration's Clang template
and ordinary parameter lists. A nested type may introduce its own T.
Do not collect the enclosing type's arguments or pool names across overloads.

A file, line and name identify candidates. For collisions the join also
checks qualified names and the spelled argument suffix without whitespace.
In the test fixture, two play methods on one line both take key. One
describes a pitch and the other a note. Giving both explanations to both
methods would still satisfy a simple nonempty check. If spelling differences
prevent a unique match, inspect unmatchedXml and the affected declaration.
Separate ambiguous declarations onto different lines when authoring new
headers. Never pick the first match or edit the generated page by hand.

Use `hasResult` for both coverage and rendering. A callback typedef describes
a type. A void function and a constructor produce no result to explain.
A deleted overload may have a return type in its exact signature, but its
`deleted` flag is true and the model clears its result and return prose.
For example, only the callable Revision::publish overload needs a return
description. Omit @return when documenting a deleted operation.

### Replay after changing the generator

Run these commands from the library directory with the site dependencies.

```sh
python3 documentation/test_api.py
python3 documentation/api.py /tmp/api.json --enforce minimidi/windows.hpp
python3 documentation/build_site.py
python3 tests/ownership.py /tmp/api.json
node tests/site.cjs
```

The ownership audit compares every generated article with adjacent
single-line /// tags in the current headers independently of Doxygen.
Extend that test reader when introducing multiline tags or a different
comment style. Keep a negative test for a type without results and a
positive one for its method. Open both destinations from the API index
and check the signature before reading the parameter and result text.
