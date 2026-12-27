# Contract deliverable template

**Required for every stage** — [Usable C++ API and executable acceptance tests](USABILITY.md). This governs design and review.

[Workflow](WORKFLOW.md) · [Plan](PLAN.md)

Use exact names in rounds.json. D03R and D04R have separate folders. Each stage contains handoff.json per WORKFLOW.

- Architect v1 and v2 contain contract.hpp, README.md, acceptance.md and analysis.md or responses.md. Include minimal conformance commands and dependency paths. No worked applications.
- Each reviewer supplies review.md and a small executable client.cpp conformance test.
- Each consumer pass supplies review.md, examples.cpp, support.hpp and CHECKS.md. Keep reusable consumer implementations in support.hpp or separate downloadable libraries. Pass two also provides the actual demo sources and embeddable player or interactive visualization, including listen.cpp for musical examples. Test the final relative layout before handing off.
- Architect final copies the exact v2 contract and acceptance answers, consumer pass two examples, support and playback files unchanged. Assemble the documentation and index.html, include source downloads, dependency instructions, outcomes and qualification limits. Publish D03R coverage.csv with the explanation. Keep public routes D03 and D04 stable and allow existing users to access the original dependency set. Do not replace hosted files before coordinator verification of the candidate.

## Browser publication

One documentation index for all 12 contracts, using the existing Labs hosting and access pattern. Each final directory includes index.html, a self-contained/read-only presentation of the actual final header, README content, diagrams and examples. Embed escaped exact header source or generate the view from that source; provide a relative link to contract.hpp for viewing/downloading. Include version or content hash, reviewed commit/provenance and links to dependencies. A user should be able to inspect the header on a phone without opening a Git client. Use legible monospace with horizontal scroll only inside code, accessible navigation, concise prose, no external scripts/CDNs needed. Mark draft/qualification status accurately. Header and doc text must not diverge. Use a real top-left miniMIDI brand link returning to the Labs index according to labs/AGENTS.md. No live hardware, automatic audio playback, private dispatch state or control endpoints.

The coordinator/Architect chooses the existing static host route or coordinates one read-only route with the host owner; do not provision three separate servers or alter authentication. Add/update the shared contract index after each accepted final page. Verify the actual served HTML, header link and exact content against the producing commit (including mobile layout, and offline file where practical). Record the real URL, revision and verification in CHECKS.md/handoff. A GitHub HTML source link alone is not a hosted Labs page. If publication is unavailable, report the blocker and hold final acceptance or obtain Jill's explicit scoped alternative. Never claim a page has been published without checking it.
