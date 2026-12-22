#pragma once
#include <cassert>
#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>

// The exact foreground and render functions from the Live test link run
// cooperatively on one host thread. Only SDK queues, reset and ID are modeled.
struct queue_t {
  unsigned size, capacity;
  std::deque<std::vector<uint8_t>> data;
};
inline void queue_init(queue_t *q, unsigned size, unsigned capacity) {
  *q = {size, capacity, {}};
}
inline bool queue_try_add(queue_t *q, const void *item) {
  if (q->data.size() == q->capacity)
    return false;
  auto first = static_cast<const uint8_t *>(item);
  q->data.emplace_back(first, first + q->size);
  return true;
}
inline bool queue_try_remove(queue_t *q, void *item) {
  if (q->data.empty())
    return false;
  std::memcpy(item, q->data.front().data(), q->size);
  q->data.pop_front();
  return true;
}
constexpr unsigned PICO_UNIQUE_BOARD_ID_SIZE_BYTES = 8;
inline void pico_get_unique_board_id_string(char *s, unsigned n) {
  assert(n >= 17);
  std::strcpy(s, "0000000000000114");
}
inline unsigned bootsel_calls, reboot_calls;
inline void reset_usb_boot(unsigned, unsigned) { ++bootsel_calls; }
inline void watchdog_reboot(unsigned, unsigned, unsigned) { ++reboot_calls; }
