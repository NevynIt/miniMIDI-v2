# Prepare on miniMIDI · R139 and R140

From labs/mmedia with Node 22, GCC 12, Arm GCC 12, Python 3, CMake, Ninja and Pico SDK 2.1.1 at /opt/pico-sdk run

    bash r142/board.sh /tmp/r142-boards
    bash r142/link.sh /tmp/r142-boards

Use a fresh destination. The first command generates reference files in bank/, checks [SHA256](sha256.txt), [file sizes and CRC32](crc.txt), disposable FAT16 and FAT32 media and [150 render vectors](vectors.txt). The second links disconnected SDK checks only. No device or network required.

## Explicit command

Use the R138 file API and fixture at e39b2fb44d33 with the finished R134 headers at e0f16135c36b, including sampler/player.hpp and crc.hpp. Use the same include paths, FatFs configuration and compiler defines as [board.sh](board.sh). Include [card.hpp](card.hpp) and [score.hpp](score.hpp). Use static storage.

    static r142::Card job;
    static files::Store v;
    // Show preview before authorizing a command. Keys 36 to 90.
    unsigned bytes = r142::estimate(); // 3182183 additional logical bytes
    // On the verified read-only mount
    bool sourceOK = job.source(v);
    // If the candidate folder exists, accept only job.verify(v, id).
    // For a new folder, after closing handles and remounting with write grant
    bool saved = job.prepare(v, id); // explicit Prepare only
    // Detach, revoke write grant and remount read-only even on failure.
    bool ready = saved && job.verify(v, id) && job.source(v);
    // Get the path of the playable small tier
    if (ready) job.pathFor(id, r142::fileCount - 1);

The board owner supplies the identity, health and free-cluster checks, fresh 16-bit folder suffix, permission and mount transitions. Allow allocation rounding for 13 files and a directory. Use a separate audited grant for the prepared set. Keep the original R138 parity gate intact. An existing complete match needs no write. Ignore incomplete sets. Never retry a failed write on the same session.

The card adapter opens only the verified original Tide WAV read-only inside the write session. It extends the R138 open operations for this pair only, through the same Store, FatFs and Device. The regular Store.create is limited to the original pair. A fresh M142hhhh directory and constant names with FA_CREATE_NEW prevent replacement. Data files precede presets. Small.dspreset is last. Every output must match length and CRC before sync and close. A failed operation may leave an incomplete folder. Visibility requires the **entire** read-only verification.

Stop voices and exports first. The foreground owner polls Device every 32 input frames and at block boundaries. Use its pump for watchdog, USB and cancellation. Report job.index, job.readBytes and job.sentBytes at a throttled cadence. The board rereads the source PCM eight times for a total of 12,582,912 bytes. Measure elapsed time through sync separately from full verification. Record the longest service gap including provider waits. [card.cpp](card.cpp) covers both synthetic FAT types, interrupted writes, cancellation, short sink, duplicate paths, verified reopen and all 55 keys. It grants writes only on disposable RAM images.

## Comparison

| Preset | Files and key ranges |
| --- | --- |
| Tide | Existing R138 stereo 48 kHz PCM24, key 36–90 at root 60 |
| Straight | S00, same mapping, exact R12 high 16 bits |
| Octaves | S00, S12 and S24, 36–60, 61–72 and 73–90 |
| Dense | S00, S06, S12, S18 and S24, 36–60, 61–66, 67–72, 73–78 and 79–90 |
| Small | U00, U12 and U24, same splits as Octaves, explicit mono mix at 12 kHz |
| Loop | Resident 2,560-frame start of U00, loop [314,1779), root 60 |

S files retain stereo 48 kHz. Numbers denote semitones above middle C. The complete comparison shares WAVs and occupies 4,755,739 bytes with the original 1,573,556 bytes. The Small preset alone uses 231,230 bytes including its three WAVs. Keep the original in place. All examples come from the R138 mathematical source.

Use R134 compact with R14, 8 × 2 KiB, 5 rolling pages, voice limit 8, default gain and fresh slot preparation per run. Call r142::tick(stage, ms, pattern, n) before servicing requests and rendering 48 frames for ms 0 through 3999. Compare interleaved stereo PCM16LE CRC32 including silence with [vectors.txt](vectors.txt). The unlimited-speed oracle uses 64 pages, 56 rolling, to avoid evictions. Only clean audio should match. Pattern 0 adds simultaneous keys 60, 72, 84, 55, 67, 79, 63 and 77. Pattern 1 spaces them by 73 ms. Pattern 2 adds keys 48 to 55 sharing a region. Use n from 1 through 8. Pattern 3 crosses ten boundaries with one score. All include pedal, releases and Panic. Recheck each last clean and first failing count three times on the target. Count distinct streaming cursors and late service independently of the mix checksum.

## Linked budget

| SDK target | Player flash / static | With writer | With writer and Prepare | Prepare increment |
| --- | ---: | ---: | ---: | ---: |
| RP2040 pico | 39,868 / 49,336 | 44,204 / 49,400 | 57,568 / 55,264 | +13,364 / +5,864 |
| RP2350B r9_weact | 38,768 / 50,564 | 42,888 / 50,628 | 55,996 / 56,492 | +13,108 / +5,864 |

All numbers are bytes. Flash spans the linked binary including tables and initialized data. Static SRAM spans the RAM vector table to the end of BSS. The common 8 KiB stack reservation is separate. These isolated builds retain a sampler, file service and disconnected provider. The deployed player, actual stack high water, watchdog timing and hardware polyphony require the two operator runs.

[Prepare](prepare.hpp) occupies 5,716 bytes, including two 2 KiB buffers and six filter histories. The 63-tap Q14 FIR uses unity DC gain, 31-frame delay compensation per stage and zero extension at file ends. The extra half octave uses 64 fractional phases. Packed input may straddle any block. Each read is at most 2 KiB, and the final output may be short. Sizes 17, 509, 1536 and 2048 produce identical files. Straight conversion drops the same low byte as R12. [generate.cpp](generate.cpp) checks every channel sample. Tide and Straight match in all 25 dry renders.
