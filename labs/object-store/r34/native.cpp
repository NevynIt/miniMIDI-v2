// Desktop transport for the exact same framing and FatFs read path.
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
static void poll();
static void sendBytes(const uint8_t *, unsigned);
#include "service.hpp"

static uint64_t wall() {
  timespec t{};
  clock_gettime(CLOCK_MONOTONIC, &t);
  return uint64_t(t.tv_sec) * 1000000 + t.tv_nsec / 1000;
}
static uint64_t start;
static uint32_t first, reads, slowest, ticks, delays[1024], worstGap, last;
static bool buffered, model, blocking, removed;
static uint32_t now() { return model ? ticks : uint32_t(wall() - start); }
static void poll() {
  auto t = now();
  if (t - last > worstGap)
    worstGap = t - last;
  last = t;
  midi.poll(t);
}
static void sendBytes(const uint8_t *p, unsigned n) {
  static unsigned offset;
  if (!first && offset > 450 && n == 2048)
    first = now();
  offset += n;
  if (buffered) {
    if (fwrite(p, 1, n, stdout) != n)
      abort();
  } else {
    auto t = wall();
    while (n) {
      auto count = write(STDOUT_FILENO, p, n);
      if (count > 0) {
        p += count;
        n -= count;
      } else if (count < 0 && (errno == EAGAIN || errno == EINTR)) {
        if (wall() - t > 2000000)
          abort();
        usleep(50);
      } else
        abort();
      poll();
    }
  }
  poll();
}
#ifndef EMBED
#include "diskio.h"
static FATFS fs;
static int fd = -1;
extern "C" DSTATUS disk_status(BYTE d) { return d || fd < 0 ? STA_NOINIT : 0; }
extern "C" DSTATUS disk_initialize(BYTE d) { return disk_status(d); }
extern "C" DRESULT disk_ioctl(BYTE, BYTE, void *) { return RES_PARERR; }
extern "C" DRESULT disk_read(BYTE d, BYTE *p, LBA_t pos, UINT n) {
  if (disk_status(d) || pos >= 32768 || !n || n > 32768 - pos)
    return RES_ERROR;
  if (removed && reads == 40) {
    close(fd);
    fd = -1;
    return RES_NOTRDY;
  }
  auto begin = now();
  if (model) {
    auto delay = delays[reads % 1024];
    while (!blocking && delay > 50) {
      ticks += 50;
      delay -= 50;
      poll();
    }
    ticks += delay;
  }
  if (pread(fd, p, n * 512, off_t(pos) * 512) != ssize_t(n * 512))
    return RES_ERROR;
  reads++;
  auto duration = now() - begin;
  if (duration > slowest)
    slowest = duration;
  poll();
  return RES_OK;
}
#endif
int main(int argc, char **argv) {
  if (argc < 3)
    return 2;
  buffered = !strcmp(argv[2], "buffered");
  if (!buffered && fcntl(STDOUT_FILENO, F_SETFL,
                         fcntl(STDOUT_FILENO, F_GETFL) | O_NONBLOCK) < 0)
    return 2;
  removed = !strcmp(argv[2], "removed");
  blocking = !strcmp(argv[2], "blocking");
  model = argc == 4;
  if (model) {
    auto f = fopen(argv[3], "r");
    if (!f)
      return 2;
    for (auto &v : delays)
      if (fscanf(f, "%u", &v) != 1 || !v || v > 100000)
        return 2;
    fclose(f);
  }
  start = wall();
  poll();
  bool success = false;
#ifndef EMBED
  struct stat info {};
  if (!lstat(argv[1], &info) && S_ISREG(info.st_mode) &&
      info.st_size == 16777216) {
    fd = open(argv[1], O_RDONLY | O_NOFOLLOW);
    success = f_mount(&fs, "", 1) == FR_OK && serve();
    f_mount(nullptr, "", 0);
    if (fd >= 0)
      close(fd);
  }
#else
  success = serve();
#endif
  if (!success)
    fallback();
  fflush(stdout);
  poll();
  unsigned load = now(), during = midi.events;
  // Account for recovery after a failed transfer as well.
  while (now() - load < 20000) {
    if (model)
      ticks += 50;
    poll();
  }
  unsigned active = 0;
  for (auto v : midi.velocity)
    active += v != 0;
  if (active != (midi.events & 1) || midi.events < during + 19)
    return 3;
  FILE *status = fopen("/proc/self/status", "r");
  char line[256];
  unsigned peak = 0;
  if (status) {
    while (fgets(line, sizeof line, status))
      if (sscanf(line, "VmHWM: %u", &peak) == 1)
        break;
    fclose(status);
  }
  fprintf(stderr, "%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n", success, first, load,
          reads, slowest, during, midi.events, midi.worst, midi.late, worstGap,
          peak);
}
