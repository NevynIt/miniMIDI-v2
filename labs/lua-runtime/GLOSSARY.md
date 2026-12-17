# miniMIDI Lua control

These terms describe how several people or controllers can operate one instrument.

## Language

**Console**

A command connection to miniMIDI, such as the USB serial port or one particular UART.

**Recovery console**

The basic controls available through a **console** even when the instrument has too little free memory for a **shell**.

**UART role**

The purpose assigned to one serial port. A port can carry a **console** or exchange binary messages with an external device.

**Shell**

One interactive Lua workspace on a **console**, with its own variables, command history and replies.
_Avoid_ using **console** and **shell** interchangeably.

**One-shot script**

A script run once in a temporary workspace. Changes it has made to the instrument can outlive that workspace.

**Live configuration**

The settings currently in effect on the instrument, shared by all **shells**. A setting can be live without being saved for the next power cycle.

**Saved configuration**

A validated set of instrument settings that can restore a playable instrument after power loss, independently of any **startup script**.

**Startup script**

An optional Lua program that proposes changes to the initial settings when miniMIDI starts. Its contents are independent of the **saved configuration**.

**Background script**

A Lua script explicitly started to keep running independently of a **shell**. A musical pattern already playing in the instrument can continue without a background script.

**Dormant Lua**

Lua is available on request and all Lua workspaces have been released. A quiet **shell** holding variables or a **background script** waiting for input still counts as active.

**Source folder**

A named place where the operator can browse and open scripts or data. The available folders and whether they accept changes depend on the instrument.

**Panic**

An explicit command to silence the instrument, including notes still held after a script ends.
