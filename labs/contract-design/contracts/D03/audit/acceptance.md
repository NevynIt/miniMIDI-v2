# Five acceptance tests · audit baseline

[Detailed answers](analysis.md) · [Reproduction and negative controls](CHECKS.md)

## 1. Independent extension

Demonstrated. Continuity rejects missing storage, reports block 41, faults on the gap to 43 and restarts at 100. This checks provider extensibility under serialized calls. No scheduler timing was tested.

## 2. Remove the examples

Partial. All four headers compile standalone. Removing D03 consumer definitions in scratch breaks D04 even for Trim alone through Clip and Kit. The original approved pair remains usable.

## 3. Coverage

The [crosswalk](coverage.csv) matches all 57 units and 90 capabilities, including 24 processing units and 46 processing capabilities. P23 and P24 expose one shared export gap. The other verdicts distinguish tested shapes from composition and inspection. Lua execution and complete Circuit replay remain open.

## 4. Planner uniformity

Partial. One constant-expression rule checks source, sink and mixed dimensions and rejects insufficient resources. Identical Work can require different entry sets and external storage. The negative native build demonstrates why the offline plan must distinguish background-only from portless per-block work.

## 5. Unused cost

Measured. The plain diagnostic object emitted no named Synth body. Enabling background exports added 188 bytes to host object text accounting. The unwanted per-block stub measured 22 and 18 bytes on M0+ and M33. Final linker retention and physical timing remain untested.
