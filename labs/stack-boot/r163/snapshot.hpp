#pragma once
#include <array>
#include <cstdint>
namespace r163 {
// Independent FAT12 example, 32 sectors in flash. No projection of live
// storage.
constexpr auto guide() {
  std::array<uint8_t, 16384> d{};
  auto copy = [&](unsigned pos, const char *text) {
    while (*text)
      d[pos++] = *text++;
  };
  d[0] = 0xeb;
  d[1] = 0x3c;
  d[2] = 0x90;
  copy(3, "MINIMIDI");
  d[12] = 2;
  d[13] = 1;
  d[14] = 1;
  d[16] = 2;
  d[17] = 16;
  d[19] = 32;
  d[21] = 0xf8;
  d[22] = 1;
  d[24] = 1;
  d[26] = 1;
  d[36] = 0x80;
  d[38] = 0x29;
  d[39] = 0x63;
  d[40] = 1;
  copy(43, "MINIMIDI   FAT12   ");
  d[510] = 85;
  d[511] = 170;
  for (unsigned f : {512, 1024}) {
    d[f] = 0xf8;
    d[f + 1] = d[f + 2] = d[f + 3] = 255;
    d[f + 4] = 15;
  }
  constexpr char text[] =
      "miniMIDI R163 I/O example\r\nUSB serial: id, host, port 0 0, panic, "
      "resume, reboot, bootsel.\r\nRead-only demonstration. The connected SD "
      "card is never shared here.\r\n";
  copy(1536, "MINIMIDI   ");
  d[1547] = 8;
  copy(1568, "PORTS   TXT");
  d[1579] = 0x21;
  d[1594] = 2;
  d[1596] = sizeof(text) - 1;
  copy(2048, text);
  return d;
}
} // namespace r163
