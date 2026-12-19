// Called only on verified B. Capture to a short circular buffer in SRAM.
// Keep aggregate levels and counters. Erase the buffer before responding.
static void microphone(bool meter) {
    if (tdm::rate)
        return reply("BUSY");
    alignas(8192) static volatile uint32_t buf[2048];
    static int off = -1;
    if (off < 0)
        off = pio_add_program(pio0, &capture_program);
    if (meter && !panel::display("tagMIC"))
        return reply("ERR display");
    if (!meter)
        panel::blank();
    constexpr uint sm = 1;
    uint channel = tdm::dma[3];
    for (auto pin : {yd::audio_bclk, yd::audio_ws, yd::mic_data})
        pio_gpio_init(pio0, pin);
    gpio_pull_down(yd::mic_data);
    pio_sm_set_consecutive_pindirs(pio0, sm, yd::audio_bclk, 2, true);
    auto cfg = capture_program_get_default_config(off);
    sm_config_set_in_pins(&cfg, yd::mic_data);
    sm_config_set_in_shift(&cfg, false, true, 32);
    sm_config_set_sideset_pins(&cfg, yd::audio_bclk);
    sm_config_set_clkdiv(&cfg, clock_get_hz(clk_sys) / 12288000.f);
    sm_config_set_fifo_join(&cfg, PIO_FIFO_JOIN_RX);
    pio_sm_init(pio0, sm, off, &cfg);
    pio_sm_exec(pio0, sm, pio_encode_set(pio_x, 30));
    auto conf = dma_channel_get_default_config(channel);
    channel_config_set_read_increment(&conf, false);
    channel_config_set_write_increment(&conf, true);
    channel_config_set_ring(&conf, true, 13);
    channel_config_set_dreq(&conf, pio_get_dreq(pio0, sm, false));
    dma_channel_configure(channel, &conf, buf, &pio0->rxf[sm], UINT32_MAX, true);
    pio0->fdebug = 0xffffffff;
    uint start = time_us_32(), last = start, pos = 0, peak = 0, local = 0, clipped = 0, nonzero = 0,
         right = 0, miss = 0, queued = 0, changes = 0, prev = 0;
    uint64_t sum = 0;
    pio_sm_set_enabled(pio0, sm, true);
    while (time_us_32() - start < 5000000) {
        uint end = ~dma_channel_hw_addr(channel)->transfer_count & ~1u;
        uint n = end - pos;
        if (n > queued)
            queued = n;
        if (n >= 2048) {
            miss += n / 2;
            pos = end;
        }
        while (pos != end) {
            int v = int32_t(buf[pos & 2047]) >> 16;
            right += (buf[(pos + 1) & 2047] >> 16) != 0;
            pos += 2;
            uint level = abs(v);
            changes += uint(v) != prev;
            prev = v;
            nonzero += level != 0;
            clipped += level > 32760;
            sum += level;
            if (level > peak)
                peak = level;
            if (level > local)
                local = level;
        }
        if (meter && time_us_32() - last > 150000) {
            last = time_us_32();
            uint8_t cmd[] = {0, 0x21, 0, 63, 0x22, 7, 7}, data[65] = {0x40};
            uint width = local ? 4 * (32 - __builtin_clz(local)) : 0;
            for (uint i = 0; i < 64; i++)
                data[i + 1] = i < width ? 0xff : 0;
            panel::write(cmd, sizeof cmd);
            panel::write(data, sizeof data);
            local = 0;
        }
    }
    uint elapsed = time_us_32() - start;
    pio_sm_set_enabled(pio0, sm, false);
    dma_channel_abort(channel);
    uint status = pio0->fdebug & 2;
    for (auto pin : {yd::audio_bclk, yd::audio_ws, yd::mic_data})
        gpio_init(pin);
    pio_sm_clear_fifos(pio0, sm);
    for (auto &value : buf)
        value = 0;
    if (meter)
        panel::blank();
    reply("MIC meter=%u us=%u samples=%u nonzero=%u changes=%u peak=%u mean_abs=%u clip=%u right=%u lost=%u "
          "queued=%u stall=%u",
          meter, elapsed, pos / 2, nonzero, changes, peak, pos ? uint(sum / (pos / 2)) : 0, clipped, right,
          miss, queued / 2, status);
}
