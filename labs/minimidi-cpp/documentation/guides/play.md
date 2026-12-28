## start

### Catch a loud hit in the mix

Layer a kick and a clap. At the loudest instant the kick contributes 24000 and the clap adds 12000. Their sum is 36000. How much of that peak can the mixer keep?

Run the starter below to see the number the mixer saves. It moves forward one block of audio, then reads the peak from the previous block. Each block covers 32 instants of sound. The starter prints the result without playing audio.

To hear how earlier sound can become an echo, open Raise the echo below and press Play.

### Run the starter

Use a C++17 compiler, CMake 3.16 or later and a build tool such as Make. Put the archive in an empty directory and open a POSIX shell there. These commands assume your build tool puts the program directly in the build directory. Run `ls` first. If miniMIDI.tar.gz is missing, change to the directory containing the download.

```sh
tar xzf miniMIDI.tar.gz
prefix="$PWD/miniMIDI"
cmake -S "$prefix/share/miniMIDI/starter" -B first -DCMAKE_PREFIX_PATH="$prefix"
cmake --build first
./first/first_block
```

Look for `Previous block, first sample = 32767`. A sample is the value of one channel at one instant. Here the largest value that fits is 32767. The mixer cuts off the part of the peak above that limit. This is clipping.

Try a quieter clap. Open `miniMIDI/share/miniMIDI/starter/main.cpp` and change the second addition from 12000 to 6000. The sum now fits. Change the expected value in the final return statement from 32767 to 30000 so the program checks the new mix.

Save the file and repeat just the last two commands. You should see 30000. If you rerun the extraction command, it will overwrite your edits. Copy the edited starter folder outside miniMIDI before extracting again.

If CMake cannot find miniMIDI, set `prefix` again from the directory above miniMIDI. Check that `$prefix/lib/cmake/miniMIDI/miniMIDIConfig.cmake` exists and repeat the configure and build commands. If the build succeeds but the last command cannot find the program, run `find first -name first_block -type f` and use the path it prints. Some tools put the executable in a Debug or Release folder.

## concepts

### Count the sound, then count the storage

Freeze the mix at the instant the kick strikes. The number that describes the signal on one channel at that instant is a sample. Take all channels at that instant together and you have a frame. Stereo gives you two samples per frame. Our example uses one channel.

Group 32 consecutive frames into a block. At 48,000 frames per second, each block lasts about 0.67 milliseconds. Looking back one block lets you inspect a recent peak.

For an echo a tenth of a second later, keep 4,800 frames of earlier sound. Divide 4,800 by 32 and you get 150 blocks of history. The eight slots in the next example illustrate storage on a smaller scale.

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

The braces in `hit{}` set every sample to zero. The first argument to `add` picks a frame. Check that the index is between 0 and 31 before you call `add` or use `sample`. Neither operation checks it for you. Reject any other index even when the signal is quiet.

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

Why does the next hit become current? Both `edit` and `advance` use 1 here, but they count from different places. The offset in `edit(1)` means one block ahead of now. The destination in `advance(1)` means block 1 counted from the beginning. Repeat `advance(1)` and you stay there. Use `advance(2)` to take the next step.

### Use a pointer for one piece of work

One owner makes all calls on this track. The owner needs one successful call to `prepare` to attach the array and clear it to silence, including the space for earlier sound. You can then fill that space with a lead-in. Keep the array alive and reserved for the track until the track and all transfers finish.

Follow `next` in the program. The pointer from `edit(1)` leads straight to the block where you want the hit. If the pointer is null, the program exits before writing. Otherwise the call to `add` writes 8000 into the first sample of that silent block.

The closing brace just after the write of 8000 ends the scope of `next`. Finish using that pointer before calling `advance`. After the move, `read()` gives you a fresh pointer to inspect the sound. A valid block full of zeros is silence. A null pointer means you cannot access the block.

For each processing job, get one local pointer per input or output. Finish using those pointers before advancing or starting a transfer. Ask again on the next pass because the same address may now hold a different block. If access fails, skip the work that needs it and check preparation, the offset and any outstanding transfer.

### Budget the array

Read the three choices in the declaration of `track` from left to right. They specify what to store, how much to keep and how far ahead to write.

`Window` names the type of data for one block. Pcm holds 32 frames of one channel. A custom type must be trivial in C++, allow copy assignment and have a size divisible by 64 bytes. Clearing assigns `Window{}`, so that value must represent silence or an empty interval. Check address alignment separately if a device requires it.

`Slots` sets the number of storage positions for those windows. Eight Pcm slots use 512 bytes plus the separate track object. Choose a nonzero power of two no greater than INT32_MAX. That lets the track use the low bits of a block number to select a slot. Blocks 0 and 8 both use slot 0.

`Future` reserves positions ahead of you. Choose zero through `Slots` minus one. Here two ahead and one current leave five for history. You can read or edit at offsets −5 through +2 inclusive. If you build a track with three ahead instead, only four past blocks fit. These choices form part of the type. The compiler checks the numeric limits. Count the current block too, so 8 − 2 − 1 = 5.

### Follow the clock

A Block counts groups of 32 frames from the start of one performance. Divide the absolute frame number by 32 and discard the remainder. Frame 63 belongs to block 1. Frame 64 starts block 2.

The unsigned 64-bit frame counter can reach block `last_block`. Leave room for every future block. Both the starting position and any advance target must be at most `minimidi::last_block - Future`. If the first start exceeds that limit, prepare returns false and leaves the array untouched. Correct the start and try again before processing. After one successful attachment, any further prepare returns false without changing the array. Check the result directly because current can be zero even before setup.

When you advance, the track clears the slots entering the new range. A jump of eight or more blocks here clears all eight slots once. Moving backwards, going too far, skipping setup or trying to reuse a slot still on loan makes `advance` return false. The track stays unchanged. Check the target before retrying. For a late transfer, follow Borrow in Tutorials.

## tutorials

### Follow one peak from the mixer to a recorder

Start with a loud hit and a softer one. Follow the loud hit as it moves into the past. Then see why the mixer sometimes has to wait for a recorder before reusing the space.

This program runs silently. Keep assertions enabled. Each `assert` checks a prediction. If the prediction is wrong, the program stops. Some checks also perform the operation, so disabling them skips steps. In an application, call each operation separately and handle its result as the starter does.

Reuse the miniMIDI directory from Getting started or extract miniMIDI.tar.gz in an empty folder to protect earlier edits. Save the complete program below as windows.cpp beside the miniMIDI directory. Run this command from the folder containing both `windows.cpp` and `miniMIDI/` with a C++17 compiler. Omit `-DNDEBUG` so the setup calls inside assertions actually run.

```sh
c++ -std=c++17 -IminiMIDI/include windows.cpp -o lesson && ./lesson
```

Run `echo $?` immediately afterward. Zero means the silent program passed. If compilation fails, correct the first diagnostic before running. An assertion failure names a prediction that did not hold. Follow the five excerpts in order after the full run.

## step-Setup

### Make room for the beat

Ring is a short name for this particular Track. It needs eight places in memory called slots. Each holds one Pcm block of 32 frames for one channel. Two slots let you prepare sound ahead. Keep one for now and you have five left for earlier sound.

The compiler checks those counts and verifies that you cannot copy the track. One owner calls the track methods. Keep the array alive and reserved for this track until the track and all transfers have finished.

Build without `-DNDEBUG`. Otherwise the compiler removes `assert(track.prepare(storage))` and later code can try to write without an array. In an application, call `prepare` outside the assertion and stop setup if it returns false.

Before `prepare`, the track has no array to read from. Preparation clears the array to silence and starts at block zero. Calling it again fails. Count five positions behind, one current and two ahead. The offsets run from −5 through +2, so the requests at −6 and +3 return null.

## step-Mix

### Put a softer hit one block ahead

Call `track.edit()` to get a pointer to the current block. A null pointer means you have no writable address. A silent block still has an address. Each sample in it is zero.

The lesson expects the write to be possible. If `block` is null, `assert(block)` stops the program before the first call to `add`.

In a small program you can exit on failure, as the Track example does. With the variable name used here, `if (!block) return 1;` exits before the write.

In a running mixer, skip the affected write if the pointer is null. Check whether preparation succeeded, whether the offset fits and whether a transfer holds the slot. Ask for a fresh pointer once the block is available.

With a valid pointer, add 24000 and 12000 at frame zero. Their sum exceeds the largest signed 16-bit value, so the mixer stores 32767.

Change the destination with edit(1). The 1 selects the next block. The 0 in add still selects its first frame. Write 8000 there. Finish using both pointers at the closing brace, before moving the track or sharing any block.

## step-Advance

### Find the same sound from a new position

Move to absolute block 1. Read at offset −1 to find 32767, then at zero to find 8000. Only your position changed for those two hits. The newly reachable block 3 gets a cleared slot.

Both `advance(0)` and `advance(minimidi::last_block)` return false. The first would rewind. The second leaves no room for the two future blocks. The exclamation mark reverses false to true, so both assertions pass. Call `track.current()` to confirm the position is still 1.

## step-Borrow

### Give a recorder time to finish

Imagine a recorder copying the peak at block 0. The track is at block 1, so `borrow(-1)` requests block 0. If `output.data` is null, send no work to the recorder. Here the assertion checks that the loan succeeded and reads the peak through `output.data`. The owner can still read the block. Editing it could change the recording halfway through, so edit returns null. Even a transfer on a different slot has to wait.

The program tries to jump from block 1 straight to block 6. A move to 5 would still leave block 0 in history. At 6, the range would run from 1 to 8. Both 0 and 8 use slot 0, so that jump would erase the sound on loan. The entire move fails and `assert(!track.advance(6))` passes.

Once the reader stops, the owner passes the original ticket to `complete`. The last call deliberately repeats the same ticket. The track rejects the duplicate. The failed advance left us at block 1, so we can now try writing into block 2. In a live mixer, skip conflicting work until the owner confirms the track accepted the ticket. Then check the clock again before retrying the move.

## step-Replace

### Bring in a new hit

The program acts as both owner and writer. The track is at block 1, so the owner calls `receive(1)` to replace block 2. If `input.data` is null, no transfer started. Skip the write. Here the assertion checks that the writer has a block and local reads cannot reach it.

The old samples may still be there. The writer clears all 32 frames and adds 4000 at frame zero. Once the writer has stopped, the owner calls `complete` and checks that the track accepted the ticket.

The second writer stops without supplying valid audio. The owner reports failure with `false`. A rejected ticket would leave the active request unchanged. Here the track accepts the ticket and clears the whole block. You now read zero where 4000 used to be. The final advance succeeds because nobody holds slot 0.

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

Check `take.data` before handing work to the recorder. If it is null, send nothing. Check preparation and the offset, then check whether another transfer is active. Only one can run per track, even for different slots. For the limit on ticket numbers, search for `Track::borrow` and choose Reference.

### Allow time for the return trip

Only the owner calls Track methods. The worker, here a recorder, reads the original audio through `take.data`. Giving the recorder that address shares access. The line that creates `recorded` makes the copy.

Before the worker starts, your application must make the prepared data and ticket visible to it. After its last access, the worker sends the unchanged ticket and outcome back to the owner. Make any writes visible to the owner before the owner calls `complete`. Track provides no synchronization. The single-threaded example shows only the order.

Lend block 0 on a track with five blocks of history. At block 5, history still includes block 0. At block 6 the track would reuse its slot. Complete the loan before moving to block 6 or jumping past it.

Allow time to send the request, do the work, return the ticket and complete the transfer. Complete the transfer before submitting another request, allowing conflicting access or reusing the slot, whichever comes first. The first position that would reuse the slot is the held block number plus the history length plus one.

If time runs out, skip conflicting work and keep the storage alive. A deadline or cancellation request cannot prove the worker has finished. Wait for confirmation that it will make no more accesses. If `complete` returns false and a transfer is still active, keep its slot reserved and wait for the matching report. Only after the track accepts the matching ticket can you reuse that slot and retry with a fresh clock reading. Before placing another track at this address, wait for every callback, including duplicates. A new track can issue the same ticket numbers.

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

A recorder can fail even when the track accepts its ticket. The owner passes the recording outcome to `complete`. The return value tells the owner whether the track accepted the report.

If `complete` returns false, the track rejected the ticket and changed nothing. Check the owner’s record of outstanding requests. The same late report from the first take can arrive at two different times.

If the track is idle, discard the duplicate. The owner has already completed the first take and has no request pending. There is nothing to wait for.

If a second take is pending, discard the old report and keep the slot reserved. Wait for the second writer’s own ticket and outcome. In the example, `read(1)` still returns null because the second writer has exclusive access.

Now follow the accepted report. The program plays both roles on one thread. The first writer starts with silence and adds a peak of 4000. The second writer stops without supplying valid audio. In `complete(second.ticket, false)` the owner reports that failure. The call returns true because the ticket matches. The track clears the whole block and releases the slot, so the first sample falls from 4000 to zero. A failed outgoing borrow leaves the sound intact.

With a separate worker, synchronize both handoffs outside Track. A writer must fill every logical field before reporting success because `receive` leaves old data in place. Pad short audio with silence. Only the owner calls `complete`, after confirming that the worker has finished accessing the block. Even after cancellation, keep the slot reserved until access has ended and the track accepts the matching ticket.

Reusing the track address takes one more step. Keep the track and storage alive until all notifications, including duplicates, have arrived. A new track at that address could issue the same numbers again.

## headers

Start with windows.hpp to follow audio from one block to the next. The eleven other module headers list declarations only. Use `minimidi.hpp` when you want to include all twelve modules at once.

## api

Search for Pcm to find the block you can mix into, or Track to see how to keep it available. Start with the class explanation, then choose a member for its exact C++ declaration. Private members explain how the library works internally.

## architecture

Follow one hit from the mixer into memory. The application supplies the array of Pcm blocks. Track remembers where to find each block. When a recorder needs more time to read one, a Transfer keeps its storage in use until the recorder finishes and the owner completes the transfer.

## cookbook

Each recipe opens at one step of the same tutorial. Open Tutorials for the build instructions and complete program. Setup and the later steps are excerpts. Use Mix and Advance to follow a peak into history. Choose Borrow to let a recorder read the original block or Replace to write a new one.

## playground

Press Play in the demo and listen for the softer repeat. Raise only the echo by an octave. Then try the silent inspector. Press `Restart track`, then `Advance one block` three times to watch a click move from two blocks ahead to one block behind. The inspector runs separately, so your edits leave the melody alone.

## glossary

Choose a term by what you want to count. A frame marks one instant across all channels. A slot holds data in memory. When a word has several meanings, check the label beside it. In C++, Track manages blocks. In music, a track can be the bass part.

## research

To trace the eight-slot example back to its design, follow the miniMIDI Contract Design link to the original audio header. Compare the rule for reusing a slot with the failed move in Borrow. The example tests that rule with a simulated reader. It doesn't measure how quickly a physical recorder can finish.

## downloads

To run the starter, download the library archive and extract it. Keep the `miniMIDI` directory intact so CMake can find both the configuration and the headers. For a longer example, save the program from Tutorials beside that directory and use the same headers. To hear the example now, open Playground. The demo ZIP contains source to build with Emscripten 3.1.64.

## credits

The miniMIDI Contract Design Consumer Engineers wrote the melody and the two readers that let you hear the original and the echo separately. Follow a credit to see how we used that work and where to find the original.
