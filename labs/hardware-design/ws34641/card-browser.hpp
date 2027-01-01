#pragma once
// Serial directory reads share core 0's FatFs mount with the PCM service.
namespace catalog {
inline DIR directory;
inline bool listing;
inline void stop() {
  if (listing)
    f_closedir(&directory);
  listing = false;
}
inline void next() {
  FILINFO f{};
  if (!listing || f_readdir(&directory, &f) != FR_OK) {
    stop();
    return resident::reply("ERR folder");
  }
  if (!f.fname[0]) {
    stop();
    return resident::reply("END");
  }
  const char *name = f.fname;
  if (strlen(name) > 255)
    name = f.altname;
  char out[518];
  out[0] = !name[0] ? 'X' : (f.fattrib & AM_DIR) ? 'D' : 'F';
  out[1] = ' ';
  unsigned n = 2;
  for (; *name; name++) {
    const unsigned c = uint8_t(*name);
    out[n++] = "0123456789abcdef"[c >> 4];
    out[n++] = "0123456789abcdef"[c & 15];
  }
  out[n] = 0;
  resident::reply(out);
}
inline void open(const char *hex) {
  stop();
  char path[256];
  unsigned len = strlen(hex);
  if (len > 510 || len % 2)
    return resident::reply("ERR path");
  for (unsigned i = 0; i < len; i += 2) {
    int a = resident::digit(hex[i]), b = resident::digit(hex[i + 1]);
    if (a < 0 || b < 0 || a * 16 + b < 32)
      return resident::reply("ERR path");
    path[i / 2] = a * 16 + b;
  }
  path[len / 2] = 0;
  if (strchr(path, ':') || strstr(path, ".."))
    return resident::reply("ERR path");
  if (!media::base && (!media::start() || f_mount(&media::fs, "", 1) != FR_OK))
    return resident::reply("ERR insert a readable FAT or exFAT card");
  listing = f_opendir(&directory, path) == FR_OK;
  next();
}
} // namespace catalog
