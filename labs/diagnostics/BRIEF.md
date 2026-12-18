# Diagnostics and logging

> **Retired as an independent lab.** Preserved for reference. See the [active assignments](../README.md#experiments).

**Goal:** complete Jill's logging and diagnostic-target ideas as a useful independent C++ module, with visible behavior under normal operation and failure. Follow [shared guidance](../AGENTS.md).

## Original work

Read [mod_Stdio.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Stdio.h), [mod_Stdio.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/mod_Stdio.cpp), [App.cpp](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/App.cpp) and [module.h](https://github.com/NevynIt/miniMIDI/blob/0554c951f9e52ea1ed30e5dffdb40c7ba37192d5/src/module.h). Recover levels/channels, filters, target registration, buffering, startup logging and the related diagnostic helpers. Check actual behavior rather than inferring delivery from names such as `flush`.

## Full experiment

Develop record capture, filtering/routing, multiple sinks, buffering, formatting/output, startup handoff, draining/shutdown and useful failure diagnostics. Complete the helper/target concepts found in the original code where they serve the design. Handle slow/failing sinks, overload, lost messages and reentrancy explicitly; keep timing-sensitive capture separate from expensive output.

The browser should expose log generation, filters, sink routing, queue occupancy, delivery/loss and failure injection. Include useful operational scenarios and inspectable traces rather than only printing messages to a console. Mock UART/display/file targets are sufficient for PC exploration.

Test the supported lifecycle and routing combinations, failure behavior and any claimed concurrency guarantees. Measure costs where relevant without building a mandatory framework for the other labs. Explain what was recovered, how to use/extend the module and what physical Pico adapters remain. Deliver the complete diagnostics experiment; firmware boot ownership and product integration are separate work.
