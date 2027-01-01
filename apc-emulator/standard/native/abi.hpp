// miniMIDI native study ABI v2. Included by both the loader and loadable code.
#ifndef MINIMIDI_NATIVE_ABI_HPP
#define MINIMIDI_NATIVE_ABI_HPP
namespace mm {
using u32 = unsigned int;
using i32 = int;
using u8 = unsigned char;
constexpr u32 abi = 0x4d4d0201u;
constexpr u32 frames = 32, rate = 48000, audioCount = 4, midiCount = 2;
enum Op : u32 { Init=1, Service=2, Command=3, Process=4, Stop=5 };
enum Format : u32 { Q15=1, F32=2, F16=3 };
struct Audio { alignas(4) u8 bytes[128]; };
struct Midi { u8 notes[128]; };
struct File { u32 size; u8 bytes[2048]; };
struct Frame {
  u32 version, format, op, block;       // 0..15
  i32 command, value, result, status;   // 16..31
  u32 micros, buttons, leds, reserved;  // 32..47, HAL snapshots
  i32 params[4];                       // 48..63
  Audio audio[audioCount];             // 64
  Midi midi[midiCount];                // 576
  i32 state[256];                      // 832, cleared on image change
  File files[2];                        // 1856, mounted by host before init
};
static_assert(sizeof(i32)==4 && sizeof(Frame)==5960,"miniMIDI ABI layout");
using Entry = int (*)(Frame*);
}
#endif
