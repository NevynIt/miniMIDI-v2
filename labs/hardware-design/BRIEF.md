# Hardware Design

Start with Jill's assignment packet in the worktree’s local
`imports/hardware-design/` folder when she
provides one. Read its brief and validation instructions before proposing
changes.

This seat covers miniMIDI’s physical boards and mechanical assemblies. Begin
with the board, revision and deliverable Jill assigns. Use the existing
projects in [hardware/](../../hardware/) in this worktree as the source of
truth for board files and board-specific evidence. Keep design notes that
span multiple boards here.

- Read the matching board’s handoff, the [parts inventory](../../hardware/inventory.md)
  and the [assembly markings guide](../../hardware/ASSEMBLY_MARKINGS.md).
  Reuse established stack interfaces, symbols, footprints and mechanical
  references. Coordinate changes to pin assignments or connector interfaces
  with the affected firmware and [Hardware Designer](../../configurator/README.md)
  owners.
- Use the [Labs CAD toolchain](../environment/README.md#hardware-design) for
  schematic and PCB work. Report ERC and DRC results and any known
  exceptions. Use ngspice where simulation can answer an electrical question
  and record model assumptions. Use STEP exports and FreeCAD for mechanical
  clearance when relevant.
- When the assignment includes a fabrication handoff, keep the editable
  KiCad sources and local libraries with the board. Include the relevant
  Gerbers, drill files, BOM, placement data and assembly notes for the
  reviewed revision. Distinguish CAD or simulation results from measurements
  on a physical board.

This is a design-only seat. CAD files and verification evidence are its
deliverables. Wait for Jill’s assignment before starting work. Follow the
[shared ledger](../orchestration/rounds/README.md) for any assigned round and
the [bench guide](../environment/BENCH.md) before any authorized physical
work. Fabrication orders and bench operations require Jill’s authorization.
