#pragma once
#include "speaker-profile.hpp"
#include "tusb.h"

// Called by the TinyUSB owner only. A single stereo OUT transfer can be in
// flight. A late frame is dropped instead of replaying old notes.
namespace standalone {
class Output {
  enum class State { absent, selecting, rate, running, failed };
  State state{};
  Speaker available[CFG_TUH_DEVICE_MAX + 1]{}, port{};
  Byte address{}, hz[3]{0x80, 0xbb, 0};
  uint32_t generation{}, submittedAt{};
  bool busy{};
  alignas(4) int16_t pcm[96]{};
  static void controlDone(tuh_xfer_t *x);
  static void sent(tuh_xfer_t *x);
  bool current(const tuh_xfer_t *x) const {
    return address && address == x->daddr && x->user_data == generation;
  }
  void finish(tuh_xfer_t *x) {
    if (!current(x))
      return;
    if (x->result != XFER_RESULT_SUCCESS) {
      state = State::failed;
      return;
    }
    if (state == State::selecting && port.setRate) {
      state = State::rate;
      tusb_control_request_t req{};
      req.bmRequestType = 0x22; // UAC1 SET_CUR on endpoint sampling frequency
      req.bRequest = 1;
      req.wValue = 0x0100;
      req.wIndex = port.endpoint;
      req.wLength = 3;
      tuh_xfer_t rate{};
      rate.daddr = address;
      rate.setup = &req;
      rate.buffer = hz;
      rate.complete_cb = controlDone;
      rate.user_data = generation;
      if (!tuh_control_xfer(&rate))
        state = State::failed;
      return;
    }
    if (state != State::selecting && state != State::rate)
      return;
    tusb_desc_endpoint_t endpoint{};
    endpoint.bLength = sizeof(endpoint);
    endpoint.bDescriptorType = TUSB_DESC_ENDPOINT;
    endpoint.bEndpointAddress = port.endpoint;
    endpoint.bmAttributes.xfer = TUSB_XFER_ISOCHRONOUS;
    endpoint.bmAttributes.sync = (port.attributes >> 2) & 3;
    endpoint.wMaxPacketSize = port.maxPacket;
    endpoint.bInterval = 1;
    state = tuh_edpt_open(address, &endpoint) ? State::running : State::failed;
  }

public:
  uint32_t completed{}, missed{}, errors{};
  bool active() const { return state == State::running; }
  bool fault(uint32_t now) const {
    return state == State::failed || (busy && now - submittedAt > 20000);
  }
  void descriptor(Byte a, const Byte *data, unsigned size) {
    if (a && a <= CFG_TUH_DEVICE_MAX)
      available[a] = Speaker::find(data, size);
  }
  void mount(Byte a) {
    if (!a || a > CFG_TUH_DEVICE_MAX || address || !available[a] ||
        tuh_speed_get(a) != TUSB_SPEED_FULL)
      return;
    port = available[a];
    address = a;
    state = State::selecting;
    ++generation;
    if (!tuh_interface_set(a, port.interface, port.alternate, controlDone,
                           generation))
      state = State::failed;
  }
  void unplug(Byte a) {
    if (a && a <= CFG_TUH_DEVICE_MAX)
      available[a] = {};
    if (a != address)
      return;
    ++generation;
    address = 0;
    state = State::absent;
    busy = false;
  }
  void send(const AudioPacket *src, uint32_t now) {
    if (!active())
      return;
    if (busy) {
      ++missed;
      return;
    }
    if (src)
      memcpy(pcm, src->pcm, sizeof pcm);
    else
      memset(pcm, 0, sizeof pcm);
    tuh_xfer_t x{};
    x.daddr = address;
    x.ep_addr = port.endpoint;
    x.buffer = reinterpret_cast<Byte *>(pcm);
    x.buflen = sizeof pcm;
    x.complete_cb = sent;
    x.user_data = generation;
    busy = true;
    submittedAt = now;
    if (!tuh_edpt_xfer(&x)) {
      busy = false;
      ++errors;
    }
  }
};
inline Output output;
inline void Output::controlDone(tuh_xfer_t *x) { output.finish(x); }
inline void Output::sent(tuh_xfer_t *x) {
  if (!output.current(x))
    return;
  output.busy = false;
  if (x->result == XFER_RESULT_SUCCESS && x->actual_len == sizeof(output.pcm))
    ++output.completed;
  else
    ++output.errors;
}
} // namespace standalone
