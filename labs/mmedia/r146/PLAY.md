# Studio146 · travel card

The Waveshare RP2040-PiZero already has the verified build. Keep its microSD installed. It starts silent. MIDI A plays the built-in synth immediately. The Linux Zero 2 W is the USB host and routes the stereo return to the sound card.

## One hub, two boards

1. Power the Linux Pi through PWR IN. Connect its **USB data** socket through a host OTG adapter to the red hub’s upstream cable. Use a power arrangement rated for all the devices.
2. Connect the Waveshare’s **J1 native USB** to the hub with a data cable. Leave its second USB socket J2 empty. Also connect the APC Key 25 mk2 and USB sound card to the hub. Start with the sound card’s output level down.
3. On the Linux Pi, run the following in a terminal. The helper uses Python 3, libasound, ALSA utilities, and permission to use audio and serial devices. Close any browser serial session or competing MIDI clients.

```sh
cat /proc/asound/cards
amidi -l
arecord -l
aplay -l
```

**Example numbers only.** Replace 2 with the miniMIDI Studio card, 3 with the APC and 4 with the external playback card. Check again after unplugging. The digital test plays middle C over MIDI and checks the USB return in memory. It never opens a playback device.

```sh
python3 studio146.py 2 status
python3 studio146.py 2 test
python3 studio146.py 2 test --patch 4
```

Try the built-in instrument first. The next command routes sound to the selected card. Bring up its level gradually. Ctrl+C stops the bridge. Repeat with Loop for a resident sample.

```sh
python3 studio146.py 2 play --apc 3 --out 4
# After Ctrl+C
python3 studio146.py 2 play --apc 3 --out 4 --patch 4
```

If a cable comes out, stop the helper, check numbers again and restart it. For stuck notes run `python3 studio146.py 2 stop`. If Linux reports a busy device, close its other audio client or select the Studio capture and sound card playback in the desktop audio router.

## Play directly from Linux

The APC is optional. Send notes from a DAW or sequencer to the Waveshare’s first USB MIDI port. Route **capture from Studio** to **playback on the sound card**, stereo 48 kHz S16_LE. Avoid feeding that output back to Studio. Here is a manual alternative to the helper. Use the same card substitutions and stop the loop with Ctrl+C.

```sh
# Terminal 1
alsaloop -C hw:2,0 -P plughw:4,0 -r 48000 -c 2 -f S16_LE -t 50000 -S 5
# Terminal 2
amidi -p hw:2,0,0 -S '90 3c 37'
sleep 1
amidi -p hw:2,0,0 -S '80 3c 00'
```

For samples, open START.HTM on the read-only Studio volume in a Web Serial browser. Connect Pico, expand **PiZero**, check the card, and load Loop with 10 pages and 4 voices. Send notes to the **second** port, `hw:2,0,1`. The serial equivalents are `open`, `play 4 10 4`, `health`, `quiet`, `off` at 115200 baud with LF endings. Wait for each reply. A failed preload keeps the old instrument. Use Unload to make space before retrying. Leave card sharing off on stage.

| Preset | Sound |
| --- | --- |
| 0 | Tide, original stereo PCM24 |
| 1 | Straight, stereo PCM16 |
| 2 | Octaves, three stereo pitches |
| 3 | Dense, five stereo pitches |
| 4 | Loop, resident mono, recommended |
| 5 | Small, three mono pitches |

## APC controls

The helper sends `apc bridge` and routes APC keys and pedal to Studio A, panel to Studio B, and Studio B back to the panel for lamps. With a loaded sample the keys default to that sample. Without the bridge the two native ports are ordinary Studio MIDI ports, with B assigned to the sampler when loaded.

- **Panic** by holding Shift and pressing Stop All Clips. Release both, then tap Play once to unlock. A second Play starts the sequence. Stop alone stops the music. K8 changes the level.
- Tap and release Shift, then choose a pad counting from the **top left**. Top pad 1 opens Keys, 3 Mixer, 4 Scenes, 6 Drums, 7 Voice. Second row pad 1 opens FX. In Voice, the left four columns choose synth programs and the right four return to the loaded sample.
- On Drums, columns select hits and rows change force. In Scenes, use a side button. On Mixer the last column controls level. This is a compact Studio mapping.
- Direct controller option for a separately checked setup only. Connect the APC alone to the Waveshare’s **J2 PIO host** through the appropriate host adapter. Keep J1 for Linux audio. Both sockets share VBUS, so avoid a second power source on J2. With the helper stopped, send `apc host` over serial. Check `ports` for `mk2=1`. `apc off` stops routing. Reboot for full PIO release. J2 MIDI and external audio discovery are experimental. Use Linux for actual sound card playback.

## Roles and recovery

For travel leave the board local. With no external wiring, `role test base` and `role test follower` rehearse internally. A wired pair needs the matching protocol and 3.3 V I²C pull-ups. Select `role follower` on one and `role base` on the other. Send `role connect` to the follower first and then to the base within three seconds. Inspect `bus`. Use `role off` for local. PIO host and the bus roles conflict.

Serial `id` identifies the board. `quiet` stops music. `off` closes the card and buses. `reboot` restarts. `bootsel` enters the ROM. If necessary use the board’s BOOTSEL key while connecting J1 and copy Studio146-PiZero.uf2 to its ROM drive, with other BOOTSEL devices disconnected. No reinstall is needed for normal use.

**Verified** on this Waveshare with a Linux bench host, digital capture, two MIDI cables, all 55 lamp addresses, APC gesture replay, SD playback, both read-only volumes and recovery. The travel Pi helper, physical mk2, red hub, external sound card and wired peers still need a joint test. Dense had occasional USB underruns during heavy simultaneous card reads. Loop was the cleaner travel choice.
