# Pico Debug Hub

The host talks to one **probe** over USB. Each **target** has its own wiring to the **probe**.

## Language

**Probe**
The Waveshare RP2040-Zero that connects the host to up to three **targets**.
_Avoid_ calling the probe a target during a **probe update**.

**Slot**
One numbered position on the **probe**, with dedicated connections for one **target**. A slot can be empty.

**Target**
The physical board connected to a **slot**. A connected board stays in its slot even when it loses power.

**Selection**
The choice of a single **slot** for SWD access. Each **target** keeps its own serial connection regardless of the selection.

**Debug session**
A debugger's use of the SWD connection to a selected **slot**. A session can remain active while the debugger waits at a breakpoint.

**RUN reset**
A reset caused by holding a **target**'s RUN input low and releasing it. A reset requested through SWD alone does not establish that the RUN wire is present.

**Probe update**
Replacement of the **probe**'s own firmware, including a return to a previous version.
_Avoid_ using “flash” alone when it could also mean programming a **target**.
