## start

### Catch a loud hit in the mix

You're layering a kick and a clap. At one instant both waveforms peak together. Will the mix preserve that peak? Run a tiny mixer, move forward one block of 32 frames (32 instants of sound) and look back at the number it kept.

For sound, open the Playground and listen for the repeat after each note. For an exact measurement, try the starter below. It prints one value without playing audio. The two numbers stand in for one instant of the drum sounds.

### Run the starter

Download miniMIDI.tar.gz. You'll need a C++17 compiler, CMake 3.16 or later and a build tool such as Make. Open a POSIX shell in a fresh directory containing the archive. These commands use a build tool that puts the executable directly in the build directory.

```sh
tar xzf miniMIDI.tar.gz
prefix="$PWD/miniMIDI"
cmake -S "$prefix/share/miniMIDI/starter" -B first -DCMAKE_PREFIX_PATH="$prefix"
cmake --build first
./first/first_block
```

Look for `Previous block, first sample = 32767`. The two contributions total 36000. Only values up to 32767 fit here, so the top of the peak gets cut off. Musicians call this clipping.

Open `miniMIDI/share/miniMIDI/starter/main.cpp`. Change 12000 to 6000 and change the expected value in the final return statement to 30000. Repeat the last two commands. Now the printed value matches the sum. If you change only the mix, the old check still expects a clipped peak and the program reports failure.

If CMake can't find miniMIDI, check that `$prefix/lib/cmake/miniMIDI/miniMIDIConfig.cmake` exists in this shell. Use the extracted directory as the prefix. The Tutorials program uses the same headers and leaves your starter edits alone.

## concepts

### Count the sound, then count the storage

Freeze the mix at the instant the kick strikes. One channel has one amplitude value there, called a sample. Take all channels at that instant together and you have a frame. Stereo gives you two samples per frame. Our example uses one channel.

Group 32 consecutive frames into a block. At 48000 frames per second, each block lasts about 0.67 milliseconds. One block back is useful for inspecting a peak. For a distinct repeat a tenth of a second later at that rate, you'd need 150 blocks of history.

A window holds data for one such interval. A slot is a place in memory large enough for one window. As the music continues, the same slot can hold many different blocks in turn.

## minimidi/windows.hpp

### Keep a sound within reach

To mix a hit, start with Pcm. To hear it again later, keep the original on a Track and have your mixer add an older block to the output. Your application supplies the clock and plays the result. Including this header alone produces no sound.

Use Block when you need to name a particular interval in the performance. Use an offset when you mean something like “the previous interval”, whichever block is playing. For a recorder that needs longer access, follow Transfer and Ticket together.

## class-Pcm

### Mix two hits at the same instant

A kick contributes 24000 and a clap contributes 12000. Add them at the same position in a block and inspect the peak.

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

The braces in `hit{}` start every sample at zero, which represents silence. The first argument to add picks the frame. Check that it's between 0 and 31 before calling add or indexing sample. Neither operation checks for you. To put the clap one frame later, move the second addition to index 1. Now the two samples hold 24000 and 12000 respectively. Update both checks to match.

Each call adds in a wider integer and immediately limits the result to −32768 through 32767. Once a peak clips, reducing the level later can't recover its shape. Leave room by lowering the contributions before you mix.

## class-Track

### Look back at the kick while preparing the next hit

Suppose you want the previous hit's peak and a place to write the next hit. A Track lets you reach both relative to the block you're processing. Each block holds 32 successive samples of one channel in this example. You supply an array for the sound. The track remembers where you are. You decide which notes to play and when to move on.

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

You see 8000, the value written into the first sample of the next block. The 1 in edit means one block ahead. The 1 in advance names block number one in the performance. Call advance with 1 again and you'll stay there. To move another step, request block 2.

### Budget the array

Window tells the track what one interval contains. Pcm holds 32 frames of one channel. A custom type must be trivial in C++, allow copy assignment and have a size divisible by 64 bytes. Clearing assigns `Window{}`, so that value must mean empty or silent. Check address alignment separately if a device requires it.

Slots counts the places available for those windows. Eight Pcm slots use 512 bytes plus the separate track object. Choose a nonzero power of two no greater than INT32_MAX. That lets the track use the low bits of a block number to select a slot. Blocks 0 and 8 both use slot 0.

Future reserves slots ahead of you. Choose zero through Slots minus one. With two ahead and one current, five remain for history. Read or edit at offsets −5 through +2 inclusive. Increase Future to three and you lose the oldest past block. These choices form part of the type and the compiler checks the numeric limits.

### Use a pointer for one piece of work

Give one owner all calls on this track. Keep the array exclusively for it until the track and all transfers finish. Prepare once before processing. Preparation clears every slot, including history. You can then fill the earlier slots with sound leading into the first beat.

For each pass through your audio processing code, get one pointer per input or output connection. Use read to inspect a block or edit to change it in place. A null pointer means the block is unavailable. Skip work that needs it and check setup, offset and any outstanding transfer. A valid pointer to silence still points to a real block.

Finish with these pointers before calling advance or starting a transfer. The braces around next show exactly where we stop. A later call can give the same address a different musical meaning. Ask again on the next pass.

### Follow the clock

A Block counts groups of 32 frames from the start of one performance. Divide the absolute frame number by 32 and discard the remainder. Frame 63 belongs to block 1. Frame 64 starts block 2.

The largest block reachable by the unsigned 64-bit frame counter is last_block. Leave room for every future block. Both the starting position and any advance target must be at most `minimidi::last_block - Future`. A second prepare or an excessive start fails without clearing storage. Check prepare directly because current can return zero even before setup.

Advance clears only slots entering the accessible range. A jump of eight or more blocks in this example clears all eight once. A backward request, excessive target, missing setup or transfer preventing reuse returns false and leaves everything in place. Check the target before retrying. For a late transfer, follow Borrow in Tutorials.

## tutorials

### Follow one peak from the mixer to a recorder

Mix a kick and a clap, prepare a softer hit and move forward. Then let a recorder hold the loud hit long enough to get in the way. You'll see where the music and the recorder need to agree on timing.

Extract miniMIDI.tar.gz as in Getting started. Save the complete program below as windows.cpp beside the extracted miniMIDI directory. Run these commands there with a C++17 compiler.

```sh
c++ -std=c++17 -IminiMIDI/include windows.cpp -o lesson
./lesson
```

A successful run finishes quietly. Each assert checks a prediction and stops the program if it fails. Keep assertions enabled because some checks perform the action too. In an application, call the operation separately and handle its result as the starter does. The excerpts belong to the same program in order.

## step-Setup

### Make room for the beat

Ring is a short name for this particular Track. It needs eight places in memory called slots. Each holds one Pcm block of 32 frames for one channel. Two slots let you prepare sound ahead. Keep one for now and you have five left for earlier sound.

The compiler checks those counts and verifies that you can't copy the track. One owner controls the array and any work still using it. Keep storage alive and reserved for that owner through the final transfer.

Before prepare, there's nowhere to read from. Preparation clears the array to silence and starts at block zero. Calling it again fails. Try counting from −5 through +2, including zero. All eight slots are spoken for, which explains why −6 and +3 return null.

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

Once the reader stops, return its ticket through complete. The last call deliberately repeats the same ticket. The track rejects it. We stay at block 1 to try recording in the opposite direction.

## step-Replace

### Bring in a new hit

Give a writer the block one step ahead, absolute block 2. While it writes, even read returns null for that slot. Old samples may still be there. Start with silence and add 4000 at frame zero so all 32 frames have known values. After the writer stops and the owner completes the transfer, the new peak is available.

Try replacing that same block again and report failure. The track accepts the ticket and clears the whole block. You now read zero where 4000 used to be. The final advance succeeds because nobody holds slot 0.

## class-Track::Transfer

### Let a recorder copy one hit

A recorder may still be reading when your mixer needs the next block. A Transfer gives the recorder a temporary pointer called data and a ticket to send back when it's done. The ticket identifies this one use of the block. Here a slot holds 32 samples of one channel. The program itself plays the recorder's part.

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

The copy keeps 24000 even after the slot becomes available again. Finish using local read and edit pointers before submitting work. Borrow gives the reader a pointer to a const window. Local reads can continue, but edits to that slot must wait. To bring sound in, receive gives a writer a mutable pointer and blocks both local reads and edits there. Use edit instead when you want to mix over existing audio.

### Decide whether to send work

Check data first. Null means send nothing. Check preparation and the offset, then check whether another transfer is active. Only one can run per track, even for different slots. If the track has issued UINT64_MAX successful reservations it cannot issue another ticket. Plan a fresh track after shutting down the old one safely.

### Allow time for the return trip

Only the owner calls track methods. Pass the pointer and ticket together to the worker. Use synchronization outside Track so the worker sees the prepared data and the owner sees finished writes when the ticket comes back. The single-threaded copy above needs no separate message exchange.

Budget time for submission, work, return and completion before another transfer, any conflicting access or the move to the held block number plus history plus one, whichever comes first. With five blocks of history, finish a borrow of block zero before advancing to six. If you miss, skip the affected work. Wait for the worker to stop, complete the transfer and retry with a fresh clock reading. Cancellation alone doesn't establish that access has ended.

## class-Track::Ticket

### Tell which recording just finished

A recorder reports twice that it finished a take. By the second report you've already started another take in the same slot. A Ticket lets the owner reject that late message without releasing the new recording.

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

Each slot holds one block of 32 samples here. Both takes target the next block. Each successful reservation pairs the track address in owner with a new nonzero number in id. Zero marks failure. Copy the supplied ticket unchanged. Never construct one from a slot number. An idle track or a ticket with the wrong owner or sequence number makes complete return false without changing anything.

### Separate the recording result from the ticket check

The example simulates a writer in the same thread. The first take fills the block with silence before adding a peak of 4000. Receive leaves old data in place, so a real writer must fill every logical field, padding short audio with silence, before reporting success.

The second writer fails. In `complete(second.ticket, false)` the argument says the recording failed. The return value is true because the owner returned the right ticket. Failed input becomes silence, including the old peak. A failed outgoing borrow leaves the sound intact.

With a separate worker, synchronize the handoff and return outside Track. Only the owner calls complete, after confirming the worker has stopped touching the block even on cancellation. Keep the track and storage alive and drain all pending notifications, including duplicates, before reusing the address. A new track at that address could issue the same numbers again.

## headers

Choose windows.hpp to follow audio from one block to the next. The other eleven headers are inventories. Use them to find names and inspect declarations while their guides are still in preparation.

## api

Search for Pcm to find the block you can mix into, or Track to see how to keep it available. Start with the class explanation, then choose a member for its exact C++ declaration. Private members explain how the library works internally.

## architecture

Follow a hit through the diagram. Your application supplies an array of Pcm blocks. Track holds a pointer into that storage and chooses which block you reach. A recorder can temporarily use one of those blocks through Transfer. The include diagram answers a separate question about which files the compiler needs.

## cookbook

To change a peak, start with Mix. To find it later, choose Advance. To send a copy to a recorder, choose Borrow. To bring a whole block back in, choose Replace. Each recipe opens inside the complete tutorial so you can see which earlier steps prepared the sound.

## playground

Listen for the gap between a melody note and its echo. Then switch your attention to the silent inspector. Step forward one block and watch which sound becomes history. The inspector lets you examine storage at your own pace. Its edits don't change the melody.

## glossary

Look up frame to count instants of sound, then slot to count places in memory. When a word has several meanings, choose the one that matches what you're working on. A track in this audio example gives you access to blocks. A sequencer track can organize notes over time.

## research

To trace the eight-slot example back to its design, start with the original miniMIDI Contract Design work on audio windows. Compare the rule for reusing a slot with the failed move in Borrow. The example tests that rule with a simulated reader. It doesn't measure how quickly a physical recorder can finish.

## downloads

Choose the library archive for the headers and starter project. Keep the extracted directory together so CMake can find both the package configuration and the headers. For a smaller experiment, open Tutorials and save the complete program beside that directory. The program still needs the headers.

## credits

The audio examples build on the miniMIDI Contract Design work. The Consumer Engineers contributed the melody used to explore delay. Follow the individual credits for the original material, its authors and how it was used here.
