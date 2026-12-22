#pragma once
#include "bank.hpp"
// CRC32 in the same order as crc.txt. Use for accidental corruption only.
namespace r142 {
constexpr uint32_t waveCRC = 0x1b8b55ca, presetCRC = 0x21098d6d;
inline constexpr uint32_t checks[] = {
    0xef967082, // S00.WAV
    0xea7c2885, // S12.WAV
    0xcf793c5e, // S24.WAV
    0x6e50f7a6, // S06.WAV
    0x2c3cd635, // S18.WAV
    0x668de064, // U00.WAV
    0x089cdad9, // U12.WAV
    0x9d9c5409, // U24.WAV
    0xc45b5db8, // Straight.dspreset
    0x3e2a3e8e, // Octaves.dspreset
    0x6cefe005, // Dense.dspreset
    0xbd387448, // Loop.dspreset
    0xb7988096, // Small.dspreset
};
static_assert(sizeof(checks) / sizeof(*checks) == fileCount);
} // namespace r142
