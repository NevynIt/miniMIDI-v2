// Direct B UART. A and C remain the shared I2C controller and witness.
// The launched sampler retains its unchanged I2C-only health interface.
void uart_request() {
  static uint8_t frame[Max+4];
  static unsigned used;
  static uint32_t last_byte;
  if (!uart_is_readable(uart0))
    return;
  auto now = time_us_32();
  if (now - last_byte > 100000)
    used = 0;
  last_byte = now;
  uint8_t byte = uart_getc(uart0);
  if ((!used && byte != 0x55) || (used == 1 && byte != 0x73)) {
    used = 0;
    return;
  }
  frame[used++] = byte;
  if (used < 4)
    return;
  unsigned n = frame[2]*256 + frame[3];
  if (n < 5 || n > Max) {
    used = 0;
    return;
  }
  if (used < n+4)
    return;
  used = 0;
  memcpy(packet, frame+4, n);
  if (crc(packet,n))
    return;
  serial = packet[0]*256 + packet[1];
  serve(n);
  uart_write_blocking(uart0, tx, Answer);
}
