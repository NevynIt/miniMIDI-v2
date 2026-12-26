#pragma once
#include "hat.hpp"
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
namespace lcd {
constexpr sockaddr_un address{AF_UNIX, "/run/mini-lcd/frame"};
constexpr auto ready = "/run/mini-lcd/ready";
struct Frame {
  hat::Screen view;
  bool buttons;
};
inline bool publish(const Frame &frame) {
  static int fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
  return sendto(fd, &frame, sizeof frame, MSG_DONTWAIT | MSG_NOSIGNAL,
                reinterpret_cast<const sockaddr *>(&address),
                sizeof address) == sizeof frame;
}
} // namespace lcd
