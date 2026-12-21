#pragma once
namespace lab {
// CDC-only native ! commands. Partial lines belong to this attachment.
struct OperatorLine {
  char data[96]{};
  unsigned used = 0;
  bool active = false, invalid = false;
  void reset() {
    used = 0;
    active = invalid = false;
  }
  template <class Command> bool consume(char c, bool start, Command command) {
    if (!active) {
      active = start && c == '!';
      return active;
    }
    if (c == 3 || c == 0x1d) {
      reset();
      return false;
    }
    if (c == '\r' || c == '\n') {
      data[used] = 0;
      if (used || invalid) command(invalid ? "" : data);
      reset();
    } else if (c >= 32 && c <= 126 && used < sizeof(data) - 1)
      data[used++] = c;
    else
      invalid = true;
    return true;
  }
};
} // namespace lab
