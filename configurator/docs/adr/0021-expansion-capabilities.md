# Describe what each expansion adds to the instrument

A player should be able to ask what a second Compute board will give them before buying or fitting it. The answer belongs in the **Firmware Designer**. The Hardware Designer can tell us which processors, sockets, links and memory devices are present. The firmware profile determines what the instrument does with them. A rack chooses which sounds and effects to run.

Start with the [general-purpose instrument](0019-generic-instrument.md) on known wiring. For each type of expansion, the firmware author chooses what one additional board contributes. Every supported board of that type gets the same choices. Adding more of them increases available capacity. It leaves sound names and pad positions intact.

| When the player adds… | What the profile can offer | What the player should see |
| --- | --- | --- |
| An Audio board | Its supported external inputs and outputs, up to the profile's channel and transport limits | New physical channels in the same list as USB audio. Assign them to logical channels using the [existing mapping rules](0010-factory-discovery.md#discovery-and-user-mappings). |
| A Compute board | More places to run the selected synths and effects. Each Compute board offers the same catalogue. | Which sounds and effects are available, and how much additional work the board can take on. The rack can keep its existing assignments. |
| A Processing board | Its own selection of instruments and effects. Candidates include a sampler with access to samples on SD and a long looper with sufficient usable memory. | Which functions this profile enables, where their data comes from and how much capacity is available. |
| A supported USB audio interface | External channels for the selected USB driver and supported device profile | A new source or destination after startup or an explicit rescan. Existing routes stay put during performance. |

The examples describe functional choices. The first module lists, voice counts, loop lengths and maximum board counts still need measurements and a decision. Show validated limits where available. A socket alone does not establish that a card is present or fast enough for a sampler. A fitted memory chip alone does not establish a safe loop length.

## What to show before installation

For each category, show the base instrument, the change from adding one board, the prerequisites and the resulting total. For two Compute boards, show one catalogue and the capacity available across the pair. Keep the same bank positions for the APC Key, Launchpad and browser. Selecting a sound from flash or SD must preserve the slot's connections.

At startup, check required hardware once. A dedicated two-Compute profile needs both boards. A general profile can play with its defined minimum and use each supported expansion for its declared role. The profile does not invent a substitute for missing required hardware. An optional display can be absent when the controls remain usable.

## Replay for the next design discussion

1. Start the basic instrument from flash and select a sound by its pad. Repeat with the optional display absent.
2. Add one Audio board and one USB interface. Show the external channels, assign one to a logical channel and recall the saved assignment with the same devices present.
3. Add a second Compute board. Compare the available voices or effect instances while keeping the sound catalogue and pad coordinates unchanged.
4. Choose a Processing profile with a sampler or a long looper. Show which storage or memory it needs before offering it. Test that requirement on the target.
5. Compare this with a dedicated setup that explicitly requires both Compute boards. With one removed, report the missing requirement and keep the [recovery path](0002-card-independent-recovery.md) available.

These are future Firmware Designer checks. The [Wired R9 tests](../../evidence/H29.md) establish connectivity for a display and a pair of processors. They supply no capacity figures for this table.
