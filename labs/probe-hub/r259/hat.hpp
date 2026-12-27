#pragma once
#include "action.h"
#include "control.h"
#include "pixel.h"
#include "tile.hpp"
namespace lcd259 {
static_assert(PX_VERSION == 1 && HC_VERSION == 1 && ACTION_VERSION == 1);
enum { Mode = 1, Pattern = 2, Trigger = 3, Bytes = 240 * 240 * 2 };
struct Controller {
  Screen ui{};
  action_peer owner{};
  action_request request{};
  uint32_t revision = 0, sequence = 0, pending = 0, session = 0,
           anchorRevision = 0;
  uint16_t device = 0;
  Byte anchor = 0, manual = 0;
  action_status status = L03_IDLE;
  bool start(action_peer p, const action_state &s, uint16_t dev,
             uint32_t generation);
  bool sync(const action_state &s);
  action_status input(const hc_batch &, action_hub &);
  bool feedback(const action_result &);
  void head(unsigned step);

private:
  void message(const char *);
  void focus();
  action_status send(action_hub &, unsigned id, unsigned value,
                     unsigned expected);
};
struct Renderer {
  px_sink sink{};
  Tile tile{};
  Screen snapshot{};
  unsigned y = 240;
  uint32_t id = 0;
  px_result init(uint8_t *target, unsigned bytes);
  px_result begin(const Screen &);
  px_result tick();
};
} // namespace lcd259
