## start

### Catch a loud hit in the mix

Layer a kick and a clap. At the loudest instant the kick contributes 24000 and the clap adds 12000. Their sum is 36000. How much of that peak can the mixer keep?

Run the starter below to see the number the mixer saves. It moves forward one block of audio, then reads the peak from the previous block. Each block covers 32 instants of sound. The starter prints the result without playing audio.

To hear how earlier sound can become an echo, open Raise the echo below and press Play.

### Run the starter

Use a C++17 compiler, CMake 3.16 or later and a build tool such as Make. Put the archive in an empty directory and open a POSIX shell there. These commands assume your build tool puts the program directly in the build directory.

```sh
tar xzf miniMIDI.tar.gz
prefix="$PWD/miniMIDI"
cmake -S "$prefix/share/miniMIDI/starter" -B first -DCMAKE_PREFIX_PATH="$prefix"
cmake --build first
./first/first_block
```

Look for `Previous block, first sample = 32767`. A sample is the value of one channel at one instant. Here the largest value that fits is 32767. The mixer cuts off the part of the peak above that limit. This is clipping.

Try a quieter clap. Open `miniMIDI/share/miniMIDI/starter/main.cpp` and change the second addition from 12000 to 6000. The sum now fits. Change the expected value in the final return statement from 32767 to 30000 so the program checks the new mix.

Save the file and repeat just the last two commands. You should see 30000. If you rerun the extraction command, it will overwrite your edits.

If CMake can't find miniMIDI, check that `$prefix/lib/cmake/miniMIDI/miniMIDIConfig.cmake` exists in this shell. Use the extracted directory as the prefix. The Tutorials program uses the same headers and leaves your starter edits alone.

## concepts

### Count the sound, then count the storage

Freeze the mix at the instant the kick strikes. The number that describes the signal on one channel at that instant is a sample. Take all channels at that instant together and you have a frame. Stereo gives you two samples per frame. Our example uses one channel.

Group 32 consecutive frames into a block. At 48000 frames per second, each block lasts about 0.67 milliseconds. One block back is useful for inspecting a peak. For a distinct repeat a tenth of a second later at that rate, you'd need 150 blocks of history.

The samples for one block form a window. A slot is the place in memory where you put that window. In an array of eight slots, block 0 and block 8 take turns using slot 0. The address stays the same even when the sound changes.

## minimidi/windows.hpp

### Keep a sound within reach

Use Pcm to mix one channel of sound, 32 samples at a time. To make an echo, keep earlier blocks on a Track so your mixer can add an older block to the current sound. Your application moves the track forward and plays the result.

Use `Block` for a position measured from the start of the performance. Use an offset for a position relative to now. At block 5, an offset of −1 reaches block 4. If a recorder needs to keep reading while the mixer moves ahead, see Transfer and Ticket.

## class-Pcm

### Mix two hits at the same instant

Put a kick and a clap in the same sample, the value of one channel at one instant. The kick contributes 24000 and the clap adds 12000. The first check below shows where the peak clips. The second checks that the next instant stays silent.

```cpp
#include <minimidi/windows.hpp>
#include <cassert>

int main() {
    minimidi::Pcm hit{};
    hit.add(0, 24000);
    hit.add(0, 12000);
    assert(hit.sample[0] == 32767);
    assert(hit.sample[1] == 0);
}
```

Pcm stores pulse-code modulation audio, a sequence of numbers describing a waveform. Each sample measures one channel at one instant. A frame groups the samples for that instant across channels. Here there's one channel, so 32 frames take 32 signed 16-bit samples, or 64 bytes. Use another Pcm for a second channel.

The braces in `hit{}` set every sample to zero. The first argument to `add` picks a frame. Check that the index is between 0 and 31 before you call `add` or use `sample`. Neither operation checks it for you.

Move the clap one frame later by changing `hit.add(0, 12000)` to `hit.add(1, 12000)`. Now the two hits land separately. Change the expected values in the two checks to 24000 and 12000, in that order, and run again.

Each call adds in a wider integer and immediately limits the result to −32768 through 32767. Once a peak clips, reducing the level later can't recover its shape. Leave room by lowering the contributions before you mix.

## class-Track

### Look back at the kick while preparing the next hit

Prepare the next hit without losing the previous one. Write a hit one block ahead and move forward to make it current. This program prints the first sample of the new block. Each block holds 32 samples of one channel.

You supply an array for the audio. A Track remembers which block is current and lets you reach backwards or forwards from there. Your application decides which notes to play and when to move on.

```cpp
#include <minimidi/windows.hpp>
#include <iostream>

int main() {
    minimidi::Pcm storage[8]{};
    minimidi::Track<minimidi::Pcm, 8, 2> track;
    if (!track.prepare(storage)) return 1;
    {
        auto* next = track.edit(1);
        if (!next) return 1;
        next->add(0, 8000);
    }
    if (!track.advance(1)) return 1;
    const auto* now = track.read();
    if (!now) return 1;
    std::cout << now->sample[0] << '\n';
}
```

The program prints 8000. Both calls use 1, but they count from different places. The offset in `edit(1)` means one block ahead of now. The destination in `advance(1)` means block 1 counted from the beginning. Repeat `advance(1)` and you stay there. Use `advance(2)` to take the next step.

### Use a pointer for one piece of work

One owner makes all calls on this track. The owner calls `prepare` once to attach the array and clear it to silence, including the space for earlier sound. You can then fill that space with a lead-in. Keep the array alive and reserved for the track until the track and all transfers finish.

Follow `next` in the program. The pointer from `edit(1)` leads straight to the block where you want the hit. If the pointer is null, the program exits before writing. Otherwise the call to `add` writes 8000 into the first sample of that silent block.

The closing brace ends your use of `next` before `advance`. After the move, `read()` gives you a fresh pointer to inspect the sound. A valid block full of zeros is silence. A null pointer means you cannot access the block.

For each processing job, get one local pointer per input or output. Finish using those pointers before advancing or starting a transfer. Ask again on the next pass because the same address may now hold a different block. If access fails, skip the work that needs it and check preparation, the offset and any outstanding transfer.

### Budget the array

Read the three choices in the declaration of `track` from left to right. They specify what to store, how much to keep and how far ahead to write.

`Window` names the type of data for one block. Pcm holds 32 frames of one channel. A custom type must be trivial in C++, allow copy assignment and have a size divisible by 64 bytes. Clearing assigns `Window{}`, so that value must represent silence or an empty interval. Check address alignment separately if a device requires it.

`Slots` sets the number of storage positions for those windows. Eight Pcm slots use 512 bytes plus the separate track object. Choose a nonzero power of two no greater than INT32_MAX. That lets the track use the low bits of a block number to select a slot. Blocks 0 and 8 both use slot 0.

`Future` reserves positions ahead of you. Choose zero through `Slots` minus one. Here two ahead and one current leave five for history. You can read or edit at offsets −5 through +2 inclusive. If you build a track with three ahead instead, only four past blocks fit. These choices form part of the type. The compiler checks the numeric limits.

### Follow the clock

A Block counts groups of 32 frames from the start of one performance. Divide the absolute frame number by 32 and discard the remainder. Frame 63 belongs to block 1. Frame 64 starts block 2.

The unsigned 64-bit frame counter can reach block `last_block`. Leave room for every future block. Both the starting position and any advance target must be at most `minimidi::last_block - Future`. A second prepare or an excessive start fails without clearing storage. Check prepare directly because current can return zero even before setup.

When you advance, the track clears the slots entering the new range. A jump of eight or more blocks here clears all eight slots once. Moving backwards, going too far, skipping setup or trying to reuse a slot still on loan makes `advance` return false. The track stays unchanged. Check the target before retrying. For a late transfer, follow Borrow in Tutorials.

## tutorials

### Follow one peak from the mixer to a recorder

Start with a loud hit and a softer one. Follow the loud hit as it moves into the past. Then see why the mixer sometimes has to wait for a recorder before reusing the space.

This program runs silently. Keep assertions enabled. Each `assert` checks a prediction and stops the program on failure. Some checks also perform the operation, so disabling them skips steps. In an application, call each operation separately and handle its result as the starter does.

Extract miniMIDI.tar.gz as in Getting started. Save the complete program below as windows.cpp beside the extracted miniMIDI directory. Run these commands there with a C++17 compiler.

```sh
c++ -std=c++17 -IminiMIDI/include windows.cpp -o lesson
./lesson
```

Success returns you to the shell without printing anything. Run the complete program once, then follow the five excerpts in order. Each uses the result of the previous step.

## step-Setup

### Make room for the beat

Ring is a short name for this particular Track. It needs eight places in memory called slots. Each holds one Pcm block of 32 frames for one channel. Two slots let you prepare sound ahead. Keep one for now and you have five left for earlier sound.

The compiler checks those counts and verifies that you can't copy the track. One owner controls the array and any work still using it. Keep storage alive and reserved for that owner through the final transfer.

Before `prepare`, the track has no array to read from. Preparation clears the array to silence and starts at block zero. Calling it again fails. Count five positions behind, one current and two ahead. The offsets run from −5 through +2, so the requests at −6 and +3 return null.

## step-Mix

### Put a softer hit one block ahead

The pointer from edit leads straight to the current block in storage. Check it before writing. The two calls add 24000 and 12000 to frame zero. The sum exceeds the largest signed 16-bit sample, so you keep 32767.

Change the destination with edit(1). The 1 selects the next block. The 0 in add still selects its first frame. Write 8000 there. Finish using both pointers at the closing brace, before moving the track or sharing any block.

## step-Advance

### Find the same sound from a new position

Move to absolute block 1. Read at offset −1 to find 32767, then at zero to find 8000. Only your position changed for those two hits. The newly reachable block 3 gets a cleared slot.

The last checks try to rewind and then jump to the last possible block. Both fail. The track moves forward and always needs two more block numbers available beyond the current one. You're still at block 1.

## step-Borrow

### Give a recorder time to finish

Imagine a recorder copying the peak at block 0. The program stands in for that recorder by reading through output.data. The owner can still read the block. Editing it could change the recording halfway through, so edit returns null. Even a transfer on a different slot has to wait.

Why does advance(6) fail? At block 5, history still reaches back to 0. At block 6 the oldest block would be 1 and the furthest ahead would be 8. Block 8 needs slot 0. The recorder still holds it, so the entire move fails.

Once the reader stops, the owner passes the original ticket to `complete`. The last call deliberately repeats the same ticket. The track rejects the duplicate. The failed advance left us at block 1, so we can now try writing into block 2.

## step-Replace

### Bring in a new hit

Give a writer the block one step ahead, absolute block 2. While it writes, even read returns null for that slot. Old samples may still be there. Start with silence and add 4000 at frame zero so all 32 frames have known values. After the writer stops and the owner completes the transfer, the new peak is available.

Try replacing that same block again and report failure. The track accepts the ticket and clears the whole block. You now read zero where 4000 used to be. The final advance succeeds because nobody holds slot 0.

## class-Track::Transfer

### Let a recorder copy one hit

Let a recorder keep a hit while the mixer moves on. A Transfer gives the recorder a temporary way to reach the original block and a ticket to return when the work is done. The recorder makes the copy.

Here the program plays both parts. Follow `take.data` to see where the recorder reads the block. The line `auto recorded = *take.data` copies all 32 samples into a separate object.

```cpp
#include <minimidi/windows.hpp>
#include <cassert>

int main() {
    minimidi::Pcm audio[8]{};
    minimidi::Track<minimidi::Pcm, 8, 2> track;
    if (!track.prepare(audio)) return 1;
    {
        auto* hit = track.edit();
        if (!hit) return 1;
        hit->add(0, 24000);
    }
    auto take = track.borrow(0);
    if (!take.data) return 1;
    auto recorded = *take.data;
    if (!track.complete(take.ticket, true)) return 1;
    assert(recorded.sample[0] == 24000);
}
```

The first sample of the copy stays at 24000 after the loan ends. Finish using local pointers from `read` or `edit` before starting a transfer.

Use `borrow` when the recorder needs to read. The recorder can read through `take.data` for the duration of the loan. Local reads can continue, but edits to that block must wait. To bring in a replacement, `receive` gives a writer exclusive access. Local reads and edits to that block must both wait. Use `edit` to mix with existing audio.

### Decide whether to send work

Check data first. Null means send nothing. Check preparation and the offset, then check whether another transfer is active. Only one can run per track, even for different slots. If the track has issued UINT64_MAX successful reservations it cannot issue another ticket. Plan a fresh track after shutting down the old one safely.

### Allow time for the return trip

Only the owner calls track methods. Send `data` and `ticket` together to the worker. Use synchronization outside Track so the worker sees the prepared data and the owner sees finished writes when the ticket comes back. The single-threaded copy above needs no separate message exchange.

Lend block 0 on a track with five blocks of history. At block 5 you still need block 0. At block 6 the track would reuse its slot. Finish the loan before that move.

Allow time to send the request, do the work, return the ticket and complete the transfer. Finish before the earliest of three events — another submission, conflicting access or an advance to the held block number plus history plus one.

If time runs out, skip the affected work. Wait for the worker to stop, complete the transfer and retry with a fresh clock reading. Cancelling a request alone cannot tell you whether the worker has stopped.

## class-Track::Ticket

### Tell which recording just finished

Imagine two takes written to the same block. The first writer reports completion twice. The second report arrives while the next take is in progress. A Ticket lets the owner recognize that old report and keep the new take protected.

Watch what happens to `saved` below. The track accepts it once. When the old ticket comes back again, the second writer still has exclusive access, so `read(1)` returns null.

```cpp
#include <minimidi/windows.hpp>
#include <cassert>

int main() {
    minimidi::Pcm audio[8]{};
    using Ring = minimidi::Track<minimidi::Pcm, 8, 2>;
    Ring track;
    if (!track.prepare(audio)) return 1;
    auto first = track.receive(1);
    if (!first.data) return 1;
    Ring::Ticket saved = first.ticket;
    *first.data = minimidi::Pcm{};
    first.data->add(0, 4000);
    if (!track.complete(saved, true)) return 1;

    auto second = track.receive(1);
    if (!second.data) return 1;
    if (track.complete(saved, true)) return 1;
    assert(!track.read(1));
    if (!track.complete(second.ticket, false)) return 1;
    const auto* result = track.read(1);
    assert(result && result->sample[0] == 0);
}
```

Both takes target the next block of 32 samples. Each successful request gets a ticket with two parts. The `owner` field identifies the track by its address. The `id` field gives the request a new nonzero number. Zero marks failure.

Return the supplied ticket unchanged. Never construct one from a slot number. If the track is idle or either field fails to match, `complete` returns false and leaves the track unchanged.

### Separate the recording result from the ticket check

This program simulates the writer on the same thread as the owner. The first take fills the block with silence before adding a peak of 4000. The call to `receive` leaves old data in place, so a real writer must fill every logical field, padding short audio with silence, before reporting success.

The second writer fails. In `complete(second.ticket, false)` the argument says the recording failed. The return value is true because the owner returned the right ticket. The track clears the whole block, so the first sample falls from 4000 to zero. A failed outgoing borrow leaves the sound intact.

With a separate worker, synchronize the handoff and return outside Track. Only the owner calls complete, after confirming the worker has stopped touching the block even on cancellation. Keep the track and storage alive and drain all pending notifications, including duplicates, before reusing the address. A new track at that address could issue the same numbers again.

## headers

Start with windows.hpp to follow audio from one block to the next. The eleven other module headers list declarations only. Use `minimidi.hpp` when you want to include all twelve modules at once.

## api

Search for Pcm to find the block you can mix into, or Track to see how to keep it available. Start with the class explanation, then choose a member for its exact C++ declaration. Private members explain how the library works internally.

## architecture

Follow one hit from the mixer into memory. The application supplies the array of Pcm blocks. Track remembers where to find each block. When a recorder needs more time to read one, a Transfer keeps its storage in use until the recorder finishes and the owner completes the transfer.

## cookbook

Each recipe opens at one step of the same tutorial. Start with Setup if you want to run the whole program. Use Mix and Advance to follow a peak into history. Choose Borrow to let a recorder read the original block or Replace to write a new one.

## playground

Press Play in the demo and listen for the softer repeat. Raise only the echo by an octave. Then try the silent inspector. Press `Advance one block` three times to watch a click move from two blocks ahead to one block behind. The inspector runs separately, so your edits leave the melody alone.

## glossary

Choose a term by what you want to count. A frame marks one instant across all channels. A slot holds data in memory. When a word has several meanings, check the label beside it. In C++, Track manages blocks. In music, a track can be the bass part.

## research

To trace the eight-slot example back to its design, follow the miniMIDI Contract Design link to the original audio header. Compare the rule for reusing a slot with the failed move in Borrow. The example tests that rule with a simulated reader. It doesn't measure how quickly a physical recorder can finish.

## downloads

To run the starter, download the library archive and extract it. Keep the `miniMIDI` directory intact so CMake can find both the configuration and the headers. For a longer example, save the program from Tutorials beside that directory and use the same headers.

## credits

The miniMIDI Contract Design Consumer Engineers wrote the melody and the two readers that let you hear the original and the echo separately. Follow a credit to see how we used that work and where to find the original.
