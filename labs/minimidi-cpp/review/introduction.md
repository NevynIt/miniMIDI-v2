# How windows.hpp keeps sound within reach

You want a plucked note to sound once at its original pitch and echo an octave higher. By the time the echo is due, the musician may be playing the next note. Which part of the earlier sound does the effect still need, and when can it give that memory back?

The miniMIDI header windows.hpp lets several parts of a program use the same stretch of sound at different times. Your application sets aside a fixed amount of memory. A **Track** keeps recent sound available while the application works on the present and prepares what comes next. The track can postpone reuse while a recorder finishes reading.

In a song, a track might be the bass part. Here a Track manages storage. Your application decides which notes to play, generates or records the sound, follows the clock and sends audio to the speakers. The track can forget old sound as the performance continues. A recording you want to keep needs storage of its own.

## How much sound fits?

A **sample** gives the signal level on one channel at one instant. A **frame** groups the samples from all channels at that instant. A **block** spans 32 consecutive frames. The type **Block** holds the number of that interval, counting from zero at the start of the performance. The sample rate determines how long the interval lasts.

A **window** holds the data for one block. For audio, **Pcm** stores 32 signed 16-bit samples of one channel in 64 bytes. It can mix a contribution into a sample, limiting each sum to the range the sample can hold. The same timing scheme can serve other data. A MIDI window, for instance, holds events that occur during those 32 frames.

You choose what each window holds, how many places in memory to give the track and how many blocks ahead you need to prepare. Each place, called a **slot**, holds one window. The slot count must be a power of two, such as eight or sixteen. One slot always belongs to the current block. The remaining slots hold earlier blocks. That earlier sound is the track’s **history**. With the same amount of memory, preparing farther ahead leaves less history for an echo.

## What changes as time passes?

The application advances the track by naming the block it wants to make current. A block number identifies a fixed interval. An **offset** counts from the current block, so the sound one block ahead becomes the current sound after a single step. It stays in the same slot.

As the track moves forward, it clears the slots it needs for newly reachable blocks. The oldest sound gives way to new space. The track cannot rewind. You can still read or change earlier sound for as long as it remains in history.

This is how the echo can change while the original stays the same. In the miniMIDI Contract Design Consumer Engineers’ melody, one reader copies the current sound for the original note. A block later the synthesizer rewrites the stored sound an octave higher. The echo reader picks up that version later. The first copy keeps its original pitch.

## Who can use a slot?

One **owner** makes all calls on a track. The application supplies an array of windows and reserves it for this track until the track and all transfers finish. The owner attaches it once during preparation. Preparation clears every window, so an empty audio window starts silent.

For immediate work, the owner can read a window or edit it in place. The track returns its address, called a pointer. A null pointer means access is unavailable and the owner must skip that access. A silent window still has an address. The owner finishes using local pointers before advancing or starting a transfer because the contents or access rights can change.

A recorder may need longer. A **Transfer** gives a worker, such as the recorder, temporary access to one window and a **Ticket** identifying the request. A reader can share the window with local readers. A writer replacing the whole window needs exclusive access. Each track allows one transfer at a time. If moving forward would reuse the reserved slot, the track refuses the entire move and leaves the sound and position unchanged.

The application coordinates the handoff. After its last access the worker returns the original ticket and reports whether the work succeeded. Only the owner can complete the transfer. Even after cancellation, the owner must confirm that access has ended and the track has accepted the ticket before reusing the slot. That acceptance releases the slot even if the work failed. A failed replacement leaves silence in an audio window, while a failed loan to a reader leaves the original sound intact.
