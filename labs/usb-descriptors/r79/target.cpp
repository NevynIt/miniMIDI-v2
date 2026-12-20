// Link-size probe for the portable component. No SDK, fake descriptors or web code.
#include "../usb-host/inventory.hpp"
using namespace bridge::inventory;
static Hub table;
extern "C" {
Result mount_usb(uint32_t path, uint8_t address, uint16_t vid, uint16_t pid, const uint8_t* config,
                 unsigned bytes, unsigned clock, uint32_t& epoch) {
    return table.attach(path, address, vid, pid, {config, bytes}, clock, epoch);
}
const Node* inspect_usb(uint32_t epoch) {
    return table.find(epoch);
}
Result open_usb(uint32_t epoch, unsigned index, uint32_t& lease) {
    return table.open(epoch, index, lease);
}
uint8_t* usb_page(uint32_t lease, unsigned logical) {
    return table.page(lease, logical).data();
}
bool complete_usb(uint32_t lease, unsigned units) {
    return table.complete(lease, units);
}
Result close_usb(uint32_t lease) {
    return table.close(lease);
}
Result remove_usb(uint32_t epoch) {
    return table.detach(epoch);
}
Usage usage_usb() {
    return table.usage();
}
}
