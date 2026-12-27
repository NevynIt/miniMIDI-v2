# R202 • Circuit ZIPs in Slice recorder

[Open on Labs](https://ai.dweomyr.it/minimidi/mmedia/assets/recorder.html) or open Recorder.html from this handoff. The mMedia landing page links to Circuit slices. The live origin on port 8107 served the exact static asset. Anonymous HTTPS reached the Cloudflare Access login redirect. Authenticated edge playback was not tested.

1. Choose Tracks or Rhythm ZIP and select the original [Tracks.zip](https://support.novationmusic.com/hc/en-gb/article_attachments/7043146414738) or [Rhythm.zip](https://support.novationmusic.com/hc/en-gb/article_attachments/4402780979986). Watch the status change from indexing to the sample count.
2. Select slot A or B and choose a numbered WAV from Pack sample. Tracks has three groups of 64. Rhythm has one group of 128. Only the chosen sample is inflated. A second ZIP can supply the other slot. Single WAV and Pack folder work separately.
3. Check the loaded filename and waveform. Enable sound if needed, press Play recording and try Stop, reverse and Mute sound. No automatic playback. Slice and Play substitute for MIDI. Save new WAV renders a separate two-second take. Source files are read-only and local.

R202 uses original MIT code and browser APIs. No ZIP library or vendor content included. See visible credits in Recorder and LICENSE. ZIP32, one disk, stored or raw DEFLATE, UTF-8 paths, no encryption. Limit 256 MiB archive, 8192 entries and 8 MiB directory. Numbered PCM WAVs only, 44-byte header, mono 48 kHz S16, 4–4718400 frames. Integrity checks on selected samples only. No session decode, vendor playback equivalence, firmware or hardware claim. Use Pack folder if raw DEFLATE is unavailable.

## Software replay

Run from labs/mmedia with Node 22 and the lab dependencies. Run npm run build, npm run snapshot and npm test. Serve dist/ at the loopback origin. Set CHROME to Chromium headless_shell if needed.

```sh
node r202/check.mjs http://127.0.0.1:8107/ /tmp/minimidi-circuit
node r202/verify.mjs /tmp/minimidi-circuit /mnt/data/Circuit/R187
```

browser.txt covers visible mobile controls, muted Web Audio peaks from each Pack, bad ZIP, no HTTP requests after opening and R193 browser regression with real WAV and folder inputs. integrity.txt checks all 320 WAVs against R187 manifests, bad CRC, oversized and truncated inputs. Shared start, audition, recovery and local export checks only. The existing sequencer, native tree writer and R199 snapshot are unchanged.
