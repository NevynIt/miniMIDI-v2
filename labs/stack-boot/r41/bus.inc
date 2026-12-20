// R41 transport adapter inside the R40 resident. No I2C traffic in a flash IRQ.
// A owns the bus. B and C only publish responses to polls.
constexpr unsigned Source = 45056;
constexpr uint8_t Target = 0x31, Witness = 0x32;
constexpr unsigned Max = 520, Answer = 52;
uint8_t address;
uint8_t rx[Max], tx[Answer], packet[Max];
volatile unsigned length, pending, position;
uint16_t serial;

uint16_t crc(const uint8_t *p, unsigned n) {
  uint16_t c = 0xffff;
  while (n--) {
    c ^= uint16_t(*p++) << 8;
    for (int i = 0; i < 8; i++)
      c = (c & 0x8000) ? (c << 1) ^ 0x1021 : c << 1;
  }
  return c;
}
void seal(uint8_t *buf, unsigned n) {
  auto c = crc(buf, n - 2);
  buf[n - 2] = c >> 8;
  buf[n - 1] = c;
}
void publish(const char *s) {
  uint8_t buf[Answer] = {uint8_t(serial >> 8), uint8_t(serial)};
  strncpy(reinterpret_cast<char *>(buf + 2), s, Answer - 5);
  seal(buf, Answer);
  auto irq = save_and_disable_interrupts();
  memcpy(tx, buf, Answer);
  restore_interrupts(irq);
}
void event(i2c_inst_t *bus, i2c_slave_event_t ev) {
  if (ev == I2C_SLAVE_RECEIVE) {
    auto byte = i2c_read_byte_raw(bus);
    if (!pending) {
      if (length < Max)
        rx[length] = byte;
      if (length <= Max)
        length = length + 1;
    }
  } else if (ev == I2C_SLAVE_REQUEST) {
    i2c_write_byte_raw(bus, tx[position % Answer]);
    position = position + 1;
  } else {
    if (length)
      pending = length;
    length = position = 0;
  }
}
void poll_bus(unsigned pitch) {
  unsigned n = pending;
  if (!n)
    return;
  auto irq = save_and_disable_interrupts();
  if (n <= Max)
    memcpy(packet, rx, n);
  pending = 0;
  restore_interrupts(irq);
  if (n < 5 || n > Max || crc(packet, n))
    return;
  serial = packet[0] * 256 + packet[1];
  if (memchr(packet + 2, 0, n - 4))
    return;
  packet[n - 2] = 0;
  auto line = reinterpret_cast<char *>(packet + 2);
  if (address == Witness) {
    publish(!strcmp(line, "STATUS") ? "C 5044187858B16B0C WITNESS"
                                    : "REJECT PEER");
    return;
  }
  if (!strcmp(line, "NOTE"))
    return publish(pitch == TEST1   ? "60 1308"
                   : pitch == TEST2 ? "60 654"
                                    : "BAD PITCH");
  // A lost the last receipt. Re-acknowledge only the same final page.
  if (verified && strlen(line) == 514 && line[0] == 'P' && line[1] == 'f') {
    for (unsigned i = 0; i < 256; i++) {
      uint8_t b = at(New + 15 * Page)[i];
      if (line[2 + 2 * i] != hex[b >> 4] || line[3 + 2 * i] != hex[b & 15])
        return publish("CONFLICT");
    }
    return publish("VERIFIED DUP");
  }
  command(line);
}
void init_pins() {
  i2c_init(i2c1, 100000);
  for (uint i : {2u, 3u}) {
    gpio_set_function(i, GPIO_FUNC_I2C);
    gpio_pull_up(i);
  }
}
void start_bus() {
  init_pins();
  address = Target;
  i2c_slave_init(i2c1, address, event);
}
void say(const char *s) {
  uart_puts(uart0, s);
  uart_putc_raw(uart0, '\n');
}

// A reads the candidate from its own data sector. The host chooses only the
// operation and page number. Repeat only idempotent data, never activation.
void request(const char *line) {
  if (!strcmp(line, "SESSION"))
    return say(serial ? "USED" : "FRESH");
  if (!strcmp(line, "ID"))
    return say("A 5044187888936B1C");
  if (!strcmp(line, "RESET"))
    reboot();
  if (*line != 'B' && *line != 'C')
    return say("INVALID");
  uint8_t dst = *line++ == 'B' ? Target : Witness;
  bool page = strlen(line) == 2 && strchr("PLX", *line) && nibble(line[1]) >= 0;
  bool fire = false;
  const char *body = line;
  char data[515] = "P";
  if (page) {
    data[1] = line[1];
    auto src = at(Source + nibble(line[1]) * Page);
    for (unsigned j = 0; j < Page; j++) {
      data[2 + 2 * j] = hex[src[j] >> 4];
      data[3 + 2 * j] = hex[src[j] & 15];
    }
    body = data;
  } else if (!strcmp(line, "BEGIN"))
    body = offer;
  else if (!strcmp(line, "ARM")) {
    body = "ACTIVATE " HASH2;
    fire = true;
  } else if (!strcmp(line, "STALL")) {
    body = "STALL " HASH2;
    fire = true;
  } else if (!strcmp(line, "DENY"))
    body = "ACTIVATE invalid";
  else if (!strcmp(line, "RESET"))
    fire = true;
  else if (strcmp(line, "STATUS") && strcmp(line, "NOTE"))
    return say("INVALID");
  if (dst == Witness)
    fire = false;
  const unsigned size = strlen(body) + 4;
  for (unsigned attempt = 0; attempt < (page ? 3u : 1u); ++attempt) {
    watchdog_update();
    serial++;
    packet[0] = serial >> 8;
    packet[1] = serial;
    memcpy(packet + 2, body, size - 4);
    seal(packet, size);
    int written = i2c_write_timeout_us(i2c1, dst, packet, size, false, 90000);
    if (written != int(size)) {
      if (!page)
        return say("NO WRITE");
      continue;
    }
    if (fire)
      return say("SENT");
    sleep_ms(!strcmp(line, "BEGIN") ? 100 : (page && line[1] == 'f' ? 25 : 5));
    // Fault injection: suppress the receipt read after a successful write.
    if (page && (*line == 'X' || (*line == 'L' && !attempt)))
      continue;
    int n = i2c_read_timeout_us(i2c1, dst, tx, Answer, false, 20000);
    if (n == Answer && !crc(tx, n) && tx[0] == packet[0] &&
        tx[1] == packet[1] && !tx[Answer - 3]) {
      uart_putc_raw(uart0, '1' + attempt);
      uart_putc_raw(uart0, ' ');
      return say(reinterpret_cast<char *>(tx + 2));
    }
  }
  say(page ? "EXHAUSTED 3" : "NO REPLY");
}
bool auxiliary() {
  for (uint i : {26u, 27u}) {
    gpio_init(i);
    gpio_pull_up(i);
  }
  sleep_ms(1);
  auto first = gpio_get_all();
  sleep_ms(1);
  unsigned strap = yd::identify(first, gpio_get_all());
  if (strap == 2)
    return false;
  const uint8_t ids[][8] = {{0x50, 0x44, 0x18, 0x78, 0x88, 0x93, 0x6B, 0x1C},
                            {0x50, 0x44, 0x18, 0x78, 0x58, 0xb1, 0x6b, 0x0c}};
  uint8_t id[8];
  auto irq = save_and_disable_interrupts();
  flash_get_unique_id(id);
  restore_interrupts(irq);
  if (strap > 1 || memcmp(id, ids[strap], 8) ||
      (!strap && !hashOK(Source, HASH2))) {
    while (true)
      watchdog_update();
  }
  init_pins();
  if (strap == 1) {
    address = Witness;
    i2c_slave_init(i2c1, address, event);
    while (true) {
      watchdog_update();
      poll_bus();
    }
  }
  char line[16];
  unsigned n = 0;
  while (true) {
    watchdog_update();
    if (!uart_is_readable(uart0))
      continue;
    char c = uart_getc(uart0);
    if (c == '\n') {
      if (n && n < sizeof line) {
        line[n] = 0;
        request(line);
      }
      n = 0;
    } else if (c < ' ' || c > '~')
      n = sizeof line;
    else if (n < sizeof line)
      line[n++] = c;
  }
}
