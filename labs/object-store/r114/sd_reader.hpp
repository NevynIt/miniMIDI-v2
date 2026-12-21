#pragma once
#include "disk.hpp"

// Optional R121 reader for an ALREADY initialized, approved block-addressed
// SDHC/SDXC. One owner holds SPI1 until detach. No FatFs or writer API here.
// Bus.select(bool) drives CS, Bus.exchange(out) clocks exactly one byte.
// Every service pass has a finite byte budget, including idle/token waits.
namespace r114 {
template <class Bus> class SdReader {
public:
  explicit SdReader(Bus &port) : bus(port) {}
  Reader reader(uint32_t sectors) { return {sectors, this, begin, abort}; }
  void step() {
    if (!token)
      return;
    for (unsigned budget = 0; budget < 32; ++budget) {
      switch (phase) {
      case Phase::select:
        bus.select(true);
        phase = Phase::idle;
        break;
      case Phase::idle:
        if (bus.exchange(0xff) == 0xff)
          phase = Phase::command;
        break;
      case Phase::command:
        bus.exchange(packet[index++]);
        if (index == sizeof packet)
          phase = Phase::response;
        break;
      case Phase::response: {
        uint8_t v = bus.exchange(0xff);
        if (v == 0)
          phase = Phase::token;
        else if (v != 0xff || ++wait >= 16) {
          if (v == 0xff)
            removed();
          else
            finish(false);
          return;
        }
        break;
      }
      case Phase::token: {
        uint8_t v = bus.exchange(0xff);
        if (v == 0xfe) {
          index = 0;
          phase = Phase::data;
        } else if (v != 0xff) {
          finish(false);
          return;
        }
        break;
      }
      case Phase::data: {
        uint8_t value = bus.exchange(0xff);
        data[index++] = value;
        crc ^= uint16_t(value) << 8;
        for (int i = 0; i < 8; ++i)
          crc = uint16_t((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
        if (index == sizeof data)
          phase = Phase::high;
        break;
      }
      case Phase::high:
        high = bus.exchange(0xff);
        phase = Phase::low;
        break;
      case Phase::low:
        finish((uint16_t(high) << 8 | bus.exchange(0xff)) == crc);
        return;
      }
    }
  }

private:
  enum class Phase { select, idle, command, response, token, data, high, low };
  Bus &bus;
  uint64_t token{};
  Phase phase{};
  uint8_t packet[6]{}, data[512]{}, high{}, wait{};
  uint16_t index{}, crc{};
  static bool begin(void *ctx, uint64_t id, uint32_t lba) {
    auto &s = *static_cast<SdReader *>(ctx);
    if (s.token || !id)
      return false;
    s.packet[0] = 0x40 | 17; // READ_SINGLE_BLOCK only
    for (unsigned i = 0; i < 4; ++i)
      s.packet[1 + i] = uint8_t(lba >> (24 - 8 * i));
    uint8_t c = 0;
    for (unsigned i = 0; i < 5; ++i) {
      c ^= s.packet[i];
      for (int bit = 0; bit < 8; ++bit)
        c = uint8_t((c << 1) ^ ((c & 128) ? 0x12 : 0));
    }
    s.packet[5] = c | 1;
    s.token = id;
    s.index = s.crc = s.wait = 0;
    s.phase = Phase::select;
    return true;
  }
  void release() {
    token = 0;
    bus.select(false);
    bus.exchange(0xff);
  }
  static void abort(void *ctx, uint64_t id) {
    auto &s = *static_cast<SdReader *>(ctx);
    if (s.token == id)
      s.release();
  }
  void finish(bool ok) {
    auto id = token;
    release();
    complete(id, ok ? data : nullptr);
  }
};
} // namespace r114
