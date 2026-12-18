# Pico Debug Hub

The host talks to one **probe** over USB. Each **target** has its own wiring to the **probe**.

## Language

**Probe**
The Waveshare RP2040-Zero that connects the host to up to three **targets**.
_Avoid_ calling the probe a target during a **probe update**.

**Slot**
One numbered position on the **probe**, with dedicated connections for one **target**. A slot can be empty.

**Bench profile**
The Zero firmware pin assignment for the installed [three-YD harness](docs/bench-harness.pdf). Slots 1, 2 and 3 use GP26–29, GP0–3 and GP4–7 respectively. The earlier **sides** profile uses the same pins in a different arrangement.

**Target**
The physical board connected to a **slot**. A connected board stays in its slot even when it loses power.

**Selection**
The choice of a single **slot** for SWD access. Each **target** keeps its own serial connection regardless of the selection.

**Debug session**
A debugger's use of the SWD connection to a selected **slot**. A session can remain active while the debugger waits at a breakpoint.

**Exclusive assignment**
The operator's grant of sole bench access to a lab for a particular **probe** and its named **targets**. It can span many **debug sessions**.

**Session owner**
The one client responsible for a **debug session**, including work submitted through its debugger. Losing contact with the client leaves the fate of outstanding work uncertain.

**RUN reset**
A reset caused by holding a **target**'s RUN input low and releasing it. A reset requested through SWD alone does not establish that the RUN wire is present.

**First installation**
The change from the incumbent firmware to the hub on a **probe**. The operator may need to put the board into its bootloader by hand.

**Probe update**
Replacement of the **probe**'s own firmware, including a return to a previous version.
_Avoid_ using “flash” alone when it could also mean programming a **target**.

**Commissioning**
The initial identification of the **target** wired to each **slot**. Fixed wiring keeps that association valid until a board or connection changes.

**Forced release**
Ending SWD access and clearing the **selection** when a **session owner** cannot finish normally. A halted **target** may remain halted.

**Recovery**
Restoring the same **probe** to a known-good build after an interrupted or unsuccessful **probe update**.
