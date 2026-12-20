struct Device {
  unsigned hub, port, vid, pid, len, ma, msc;
};
static Device list[10];
static uint8_t drive;
static bool lost;
extern "C" void tuh_umount_cb(uint8_t) { lost = true; }
extern "C" void tuh_enum_descriptor_device_cb(uint8_t a,
                                              const tusb_desc_device_t *d) {
  if (a >= 10)
    return;
  tuh_bus_info_t b{};
  tuh_bus_info_get(a, &b);
  list[a] = {b.hub_addr, b.hub_port, d->idVendor, d->idProduct};
  if (d->idVendor == 0x09e8)
    busy_wait_ms(50);
}
extern "C" bool
tuh_enum_descriptor_configuration_cb(uint8_t a, uint8_t,
                                     const tusb_desc_configuration_t *c) {
  if (a >= 10)
    return false;
  auto &d = list[a];
  d.len = c->wTotalLength;
  d.ma = c->bMaxPower * 2;
  auto p = (const uint8_t *)c;
  for (unsigned i = 0; i + 2 <= d.len && p[i] >= 2 && i + p[i] <= d.len;
       i += p[i])
    if (p[i + 1] == 4 && p[i] >= 9 && p[i + 5] == 8 && p[i + 6] == 6 &&
        p[i + 7] == 80)
      d.msc = p[i + 2] + 1;
  if (!drive && d.vid == 0x8644 && d.pid == 0x800b && d.len == 32 &&
      d.ma == 100 && d.msc == 1 && d.port == 3 && d.hub < 10 &&
      list[d.hub].vid == 0x0bda && list[d.hub].pid == 0x5411 &&
      !list[d.hub].hub) {
    drive = a;
    return true;
  }
  return d.vid == 0x0bda && d.pid == 0x5411;
}
#include "storage.hpp"
