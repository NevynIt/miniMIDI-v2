# miniMIDI on Android with one USB cable

R154 covered the standalone Android player. R170 covers the common player and simulated devices. Testing with a physical phone remains separate.

**First test.** Connect an APC Key 25 mk2 directly to a battery-powered Android phone with a single USB data cable. Open the app offline, play the keyboard and hear a built-in instrument through the phone speaker. Check that the phone powers the controller, both MIDI ports work, and the pads light up in response to changes. Repeat after reconnecting during a held chord and verify note release and Panic.

**Then play a set.** Reuse the C++ engine, APC pages and mappings from the Zero 2 W player. Play drums, record a sequence, change instruments, patch effects and mix from the APC. The screen can show controls, levels and the sample browser. Use the existing mMedia catalog to download a SoundFont and a Decent Sampler pack, then restart offline and play both. With explicit permission, record a sound on the phone mic and play it back from a pad. Keep live mic monitoring off.

**Measure on a real phone.** Report the phone, OS, cable, key-to-speaker latency, LED response, dropouts, usable polyphony and battery drain during a sustained set. Try a screen lock and an audio interruption. Record any need for external power separately so the one-cable result is clear.

Candidate interfaces include [Android USB host](https://developer.android.com/develop/connectivity/usb/host), [MidiManager](https://developer.android.com/reference/android/media/midi/MidiManager) and [Oboe for C++ audio](https://developer.android.com/games/sdk/oboe/low-latency-audio). Compare musical behavior with the Pi using the same show and MIDI events.
