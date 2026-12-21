#pragma once

namespace mm {
// Full-speed periodic transaction time in ns, as in Linux usb_calc_bus_time.
// One worst-case transaction per polling interval. The caller chooses overhead.
constexpr unsigned transactionNs(unsigned bytes, unsigned overhead) {
    return 1000 + overhead + 8354 * (31 + 10 * (56 * bytes / 6)) / 1000;
}
} // namespace mm
