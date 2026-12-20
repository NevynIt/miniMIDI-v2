namespace {
bool selected = false, verified = false;
unsigned mode, textFlash, dataFlash, traffic;
unsigned heapBefore, heapReady, stackSetup;

// No flash erase, program or reset command is exposed by this image.
// The same host first verified all scratch bytes in ROM. Check them again
// through the CPU's XIP mapping before allowing a flash fetch or DMA read.
unsigned flashProof() {
    auto irq = save_and_disable_interrupts();
    rom_connect_internal_flash();
    rom_flash_exit_xip();
    rom_flash_flush_cache();
    rom_flash_enter_cmd_xip();
    restore_interrupts(irq);
    auto *flash = reinterpret_cast<const volatile uint8_t *>(0x10100000);
    unsigned value = 2166136261u;
    for (unsigned i = 0; i < 8192; ++i)
        value = (value ^ flash[i]) * 16777619u;
    return value;
}
} // namespace

void select_trial(const char *cmd) {
    selected = false;
    if (std::strlen(cmd) == 9 && cmd[0] == 'X') {
        char proof[11];
        std::snprintf(proof, sizeof proof, "X%08x", flashProof());
        verified = !std::strcmp(cmd, proof);
        return reply(verified ? "R16 verified\n" : "R16 mismatch\n");
    }
    if (std::strlen(cmd) != 4 || cmd[0] < '0' || cmd[0] > '4' || cmd[1] < '0' || cmd[1] > '1' ||
        cmd[2] < '0' || cmd[2] > '1' || cmd[3] < '0' || cmd[3] > '3')
        return reply("R16 invalid\n");
    mode = cmd[0] - '0';
    textFlash = cmd[1] - '0';
    dataFlash = cmd[2] - '0';
    traffic = cmd[3] - '0';
    if (!verified && (textFlash || dataFlash || (traffic & 2)))
        return reply("R16 locked\n");
    StackWatermark water;
    heapBefore = heap();
    water.paint();
    selected = r16::select(mode, textFlash, dataFlash);
    stackSetup = water.peak();
    heapReady = heap();
    reply(selected ? "R16 ready\n" : "R16 rejected\n");
}
