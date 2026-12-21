// Memory controller only. One bulk transaction per endpoint per virtual frame.
// Results measure packet scheduling, not processor runtime or physical timing.
#include "controller.inc"
#include "reader.hpp"
#include "player.hpp"
#include "embedded.hpp"
#include <string_view>
#include <vector>

namespace {
std::string_view scenario;
std::vector<uint8_t> disk(16u << 20);
msc_cbw_t cbw{};
unsigned transferred{}, commands{}, reads{}, frames{}, received{}, sent{}, lampsOut{};
Lamps leds;
unsigned shortRead{}, stall{};
bool pulled{};
constexpr Packet pair[] = {key, off, pad, up};
void advance() {
  if (!storage.buffer)
    return;
  if (stall) {
    --stall;
    return;
  }
  auto &s = storage;
  auto *p = s.buffer;
  if (!(s.ep & 128)) {
    assert(s.size == sizeof cbw);
    memcpy(&cbw, p, sizeof cbw);
    assert(cbw.signature == MSC_CBW_SIGNATURE && cbw.lun == 0);
    const auto opcode = cbw.command[0];
    // Never answer a write. Only probe, capacity and read are permitted.
    assert(opcode == 0 || opcode == 0x25 || opcode == 0x28);
    ++commands;
    if (opcode == 0x28) {
      ++reads;
      if (scenario == "timeout" && reads == 11)
        stall = 300;
      if (scenario == "late" && reads == 11)
        stall = 180;
      if (scenario == "budget")
        stall = 175;
    }
    transferred = 0;
    s.done(s.size);
  } else if (s.size == sizeof(msc_csw_t)) {
    msc_csw_t status{};
    status.signature = MSC_CSW_SIGNATURE;
    status.tag = cbw.tag;
    status.data_residue = shortRead;
    if (scenario == "badtag" && reads == 11)
      ++status.tag;
    memcpy(p, &status, sizeof status);
    s.done(s.size);
  } else if (cbw.command[0] == 0x25) {
    assert(s.size == 8);
    const uint32_t cap[] = {tu_htonl(uint32_t(disk.size() / 512 - 1)), tu_htonl(512)};
    memcpy(p, cap, 8);
    s.done(8);
  } else {
    assert(cbw.command[0] == 0x28 && s.size == cbw.total_bytes && s.size <= 2048);
    unsigned lba = 0;
    for (int i = 2; i < 6; ++i)
      lba = lba * 256 + cbw.command[i];
    assert(s.size == 512u * (256 * cbw.command[7] + cbw.command[8]));
    assert(lba < disk.size() / 512 && 512 * lba + s.size <= disk.size());
    const unsigned n = std::min(s.size - transferred, 64u);
    memcpy(p + transferred, &disk[lba * 512 + transferred], n);
    transferred += n;
    if (scenario == "short" && reads == 11) {
      shortRead = s.size - transferred;
      assert(shortRead);
      s.done(transferred);
    } else if (transferred == s.size)
      s.done(s.size);
  }
}
void poll() {
  if (scenario == "pull" && reads == 11 && !pulled) {
    pulled = true;
    assert(interrupt.buffer);
    nodes[4].connected = 0;
    nodes[4].change = 1;
    *interrupt.buffer = 16;
    interrupt.done(1);
  }
  ++frames;
  if (in.buffer) {
    memcpy(in.buffer, pair[sent++ % 4].data(), 4);
    in.done(4);
  }
  if (out.buffer) {
    for (unsigned j = 0; j < out.size; j += 4)
      assert(!memcmp(out.buffer + j, lamp(lampsOut++ % 55).data(), 4));
    out.done(out.size);
  }
  if (frames % 100 == 1)
    leds = {};
  leds.paint(host, Origin::Apc, lamp);
  tick();
  host.drain([](Origin, uint32_t) { assert(false); },
             [](const Event &e) {
               const auto p = pair[received++ % 4];
               assert(e.origin == Origin::Apc && e.cable == p[0] >> 4 && e.status == p[1] &&
                      e.data1 == p[2] && e.data2 == p[3]);
             });
}
uint32_t clockMs() { return ms; }
} // namespace

extern "C" void show(const mmb1::Bank *);
int main(int argc, char **argv) {
  assert(argc == 3);
  scenario = argv[2];
  const bool partitioned = scenario == "fat32" || scenario == "exfat";
  if (partitioned)
    disk.resize(64u << 20);
  FILE *f = fopen(argv[1], "rb");
  assert(f && fread(disk.data(), 1, disk.size(), f) == disk.size());
  fclose(f);
  unsigned fileSlot = usb_bank::idCount == 1;
  auto entry = &disk[101 * 512 + 64 + 32 * fileSlot];
  unsigned first = entry[26] + 256 * entry[27];
  if (scenario == "corrupt")
    disk[(97 + (first - 2) * 4) * 512 + 123] ^= 1;
  if (scenario == "noindex")
    disk[101 * 512 + 64 + 3 * 32] = 0xe5;
  if (scenario == "truncated")
    --entry[28];
  assert(host.begin(true) && host.hosting());
  hcd_event_device_attach(1, false);
  tick(500);
  assert(viaRequests == 1 && interrupt.buffer);
  connect(3);
  connect(2);
  connect(1);
  assert(ports[nodes[3].addr].cdc && ports[nodes[2].addr].audio && host.online(Origin::Apc));
  if (scenario == "other")
    nodes[4].pid = 0x1100;
  if (scenario != "absent")
    connect(4);
  uint8_t addr = nodes[4].addr;
  if (addr) {
    tuh_bus_info_t path{};
    assert(tuh_bus_info_get(addr, &path) && path.hub_port == 4 && path.hub_addr == nodes[0].addr);
    assert(tuh_msc_mounted(addr) && tuh_msc_get_maxlun(addr) == 1);
  }
  const auto selected = usb_bank::fixtureAddress();
  assert(selected == (scenario == "other" ? 0 : addr));
  auto &b = usb_bank::boot;
  auto result = b.load(selected, poll, clockMs);
  unsigned requests = reads, during = received, replies = lampsOut;
  assert(requests == b.reads);
  assert(commands == (addr ? 2u : 0u) + requests); // one ready check, one capacity probe
  if (scenario == "good" || scenario == "late" || partitioned) {
    unsigned expectedTime = scenario == "fat32" ? (fileSlot ? 321 : 1381)
                            : scenario == "exfat"
                                ? (fileSlot ? 301 : 1193)
                                : (fileSlot ? 281 : 1173) + (scenario == "late" ? 180 : 0);
    assert(expectedTime == b.elapsed);
  }
  assert(sent == received && !host.count[slot(Origin::Apc)].drops);
  if (scenario == "timeout")
    for (int i = 0; i < 350; i++)
      poll(); // allow the old session to finish
  if (scenario == "pull") {
    assert(pulled && !tuh_msc_mounted(addr));
    assert(!memcmp(b.arena, "MMB1", 4) && !b.published());
  }
  assert(result == b.load(addr, poll, clockMs)); // no replay on late reply or second call
  if (addr && !pulled)
    connect(4, false);
  assert(ports[nodes[3].addr].mounted && ports[nodes[2].addr].mounted && host.online(Origin::Apc));
  for (unsigned i = 0; i < 24; i++)
    poll();
  assert(sent == received && !host.count[slot(Origin::Apc)].drops && received >= during + 24 &&
         reads == requests);
  mmb1::Bank fallback{};
  assert(mmb1::decode(mmb1::embedded, sizeof mmb1::embedded, fallback) == mmb1::Error::ok);
  r99::Player player;
  player.bind(result, &fallback);
  using usb_bank::Result;
  const bool success = partitioned || scenario == "good" || scenario == "late";
  assert(success == (result != nullptr));
  uint32_t crc = 0;
  if (success) {
    assert(b.result == Result::ready && during > 0 && replies >= 55);
    assert(player.source(8) == (fileSlot ? r99::Source::flash : r99::Source::sd));
    assert(player.strike({1, 1}, 0, 9, 72, 127));
    std::vector<uint8_t> pcm;
    for (int i = 0; i < 11136; ++i) {
      int dry[8]{};
      player.mix(dry);
      pcm.push_back(uint8_t(dry[0]));
      pcm.push_back(uint8_t(unsigned(dry[0]) >> 8));
    }
    crc = mmb1::crc32(pcm.data(), pcm.size());
    assert(crc == 0x4ba09cca && !player.active());
  } else {
    auto expected = (scenario == "absent" || scenario == "other")   ? Result::absent
                    : scenario == "truncated"                       ? Result::size
                    : scenario == "noindex"                         ? Result::index
                    : scenario == "corrupt"                         ? Result::corrupt
                    : scenario == "pull"                            ? Result::lost
                    : scenario == "timeout" || scenario == "budget" ? Result::timeout
                                                                    : Result::io;
    if (b.result != expected)
      fprintf(stderr, "%s result=%d expected=%d\n", argv[2], int(b.result), int(expected));
    assert(b.result == expected);
    assert(!player.strike({1, 1}, 0, 9, 72, 127) && player.strike({1, 1}, 0, 8, 60, 127));
    player.panic();
    assert(!player.active());
  }
  if (scenario == "good" || (scenario == "absent" && fileSlot))
    show(result);
  assert(reads == requests);
  printf("%s %-9s %-5s %4u %3u %3u %3u %4u %4u %08x\n", fileSlot ? "Halo" : "Full", argv[2],
         success ? "RAM" : "flash", b.elapsed, requests, b.sectors, b.longest, during, replies,
         crc);
}
