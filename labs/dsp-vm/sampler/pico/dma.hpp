// Feed the SPI FIFO while the CPU renders. DMA snoops the on-card CRC16.
static bool useDma = true;
static void setupDma() {
    dma_claim_mask(3);
    auto rx = dma_channel_get_default_config(0);
    channel_config_set_transfer_data_size(&rx, DMA_SIZE_8);
    channel_config_set_read_increment(&rx, false);
    channel_config_set_write_increment(&rx, true);
    channel_config_set_dreq(&rx, DREQ_SPI1_RX);
    dma_channel_configure(0, &rx, nullptr, &spi_get_hw(spi1)->dr, 512, false);
    auto tx = dma_channel_get_default_config(1);
    channel_config_set_transfer_data_size(&tx, DMA_SIZE_8);
    channel_config_set_read_increment(&tx, false);
    channel_config_set_write_increment(&tx, false);
    channel_config_set_dreq(&tx, DREQ_SPI1_TX);
    static const uint8_t pad = 0xff;
    dma_channel_configure(1, &tx, &spi_get_hw(spi1)->dr, &pad, 512, false);
    dma_sniffer_enable(0, 2, true);
}
static bool receivePage(uint8_t *dst) {
    dma_sniffer_set_data_accumulator(0);
    dma_channel_set_write_addr(0, dst, false);
    dma_start_channel_mask(3);
    auto t = time_us_32();
    while (dma_channel_is_busy(0)) {
        if (time_us_32() - t > 25000) {
            dma_channel_abort(1);
            dma_channel_abort(0);
            return false;
        }
    }
    __compiler_memory_barrier();
    unsigned hi = x();
    auto expected = (hi << 8) | x();
    return uint16_t(dma_sniffer_get_data_accumulator()) == expected;
}
