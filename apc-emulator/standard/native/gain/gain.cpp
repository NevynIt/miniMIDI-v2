#include "scale.hpp"

struct Gain : mm::Module<Gain> {
  int init() { return command(7, control<0>()); }

  int command(int code, int value) {
    const int status = gain::set_control(control<0>(), code, value);
    if (status == mm::Ok) result(value);
    return status;
  }

  int process() {
    return gain::scale(audio<0>(), audio<1>(), control<0>());
  }
};

MM_EXPORT(Gain)
