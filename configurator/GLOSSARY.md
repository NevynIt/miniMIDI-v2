# miniMIDI Configurator

These terms describe what a player can save and what the instrument needs to play it. See [the five file types](docs/adr/0006-reusable-profiles-and-songs.md) and [the other miniMIDI glossaries](../GLOSSARY-MAP.md).

## From parts to music

**Hardware profile**

A description of one type of board, peripheral or platform. A Pico and an OLED each have a profile.

**Hardware design**

The components, positions and connections of one planned or assembled device. Two displays of the same type share a **hardware profile** but occupy different positions in the design.

**Firmware profile**

The operating choices for a device, including supported expansions, services, memory layout, available modules and a default **startup rack**. A single **hardware design** can support several firmware profiles.

**Installed library**

The modules and assets available to the instrument. A **rack** can use a small part of a large library.

**Rack**

The instruments, effects and other modules chosen for a particular sound or task, together with their settings and connections. Several racks can use the same **firmware profile**.

**Startup rack**

The **rack** selected for the next boot. It defaults to the choice in the **firmware profile** unless the player explicitly selects a compatible alternative.

**Song**

Musical work saved with a reference to the **rack slot** used when the song was prepared. Opening it leaves the current **rack** active.

## Selecting a sound

**Sound bank**

An ordered set of instruments or effects that a player can choose from.

**Bank position**

The place of a sound in a **sound bank**. A player can choose the piano at A1 and load it into **module slot** 3.

**Voice**

One sounding instance of an instrument. A chord can use several voices in one **module slot**.

## Board positions and slots

**Board position**

A physical location on a Base, including the bay or face and the height in the stack. A replacement board can occupy the same position.

**Module slot**

A place in a **rack** for an instrument, effect or other module. A dynamic slot keeps its connections when a compatible module replaces the previous one.

**Rack slot**

A place in storage for a **rack**. A **song** referring to rack slot 25 points to whatever rack is saved there today.

For the positions used when sending audio between processors, see [Audio Buffers](../labs/audio-buffers/GLOSSARY.md).
