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
  overloads can be ambiguous. XML ref IDs are diagnostic only.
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
