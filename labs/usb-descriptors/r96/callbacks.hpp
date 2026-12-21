#pragma once
// TinyUSB host callbacks shared with the memory-controller test.
extern "C" {
bool tuh_enum_descriptor_configuration_cb(uint8_t addr, uint8_t, const tusb_desc_configuration_t* cfg) {
    ++r96::configs;
    if (addr > CFG_TUH_DEVICE_MAX)
        return true; // Hub addresses are outside the peripheral table.
    auto& port = r96::ports[addr];
    port = {};
    return cfg->wTotalLength <= CFG_TUH_ENUMERATION_BUFSIZE &&
           port.describe(reinterpret_cast<const uint8_t*>(cfg), cfg->wTotalLength);
}
void tuh_mount_cb(uint8_t a) {
    if (a <= CFG_TUH_DEVICE_MAX)
        r96::ports[a].mounted = true;
}
void tuh_umount_cb(uint8_t a) {
    if (a <= CFG_TUH_DEVICE_MAX)
        r96::ports[a] = {};
}
void tuh_midi_mount_cb(uint8_t idx, const tuh_midi_mount_cb_t* it) {
    uint16_t vid, pid;
    if (tuh_vid_pid_get(it->daddr, &vid, &pid))
        r96::host.mount(idx, vid, pid, it->rx_cable_count, it->tx_cable_count);
}
void tuh_midi_umount_cb(uint8_t idx) {
    r96::host.detach(r96::host.token(idx));
}
void tuh_midi_rx_cb(uint8_t idx, uint32_t) {
    r96::Packet pkt;
    // Drain even an ignored interface. One USB FS bulk transaction is <=64 B.
    while (tuh_midi_packet_read(idx, pkt.data()))
        r96::host.receive(r96::host.token(idx), pkt, time_us_32());
}
void tuh_midi_tx_cb(uint8_t idx, uint32_t n) {
    r96::host.complete(idx, n);
}
}
