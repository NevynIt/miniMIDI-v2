// Run only via lcd_test.sh, in a temporary directory with redirected paths.
#define LCD_TEST
#include "lcd.cpp"
#include <cassert>
#include <sys/wait.h>
struct Fake {
  int count = 0;
  int frame = 0;
  int fail = 0;
  bool reset(bool) { return true; }
  bool light(bool) { return true; }
  bool command(Byte c, const Byte *p, unsigned n) {
    if (++count == fail)
      return false;
    if (c == 0x2c) {
      assert(n == 1920);
      if (!frame)
        for (unsigned i = 0; i < n; i += 2)
          assert(p[i] == 0x4f && p[i + 1] == 0x95);
      static FILE *out;
      if (!out) {
        char name[32];
        sprintf(name, "%d.raw", frame);
        out = fopen(name, "wb");
      }
      assert(fwrite(p, 1, n, out) == n);
      if (ftell(out) == 115200) {
        fclose(out);
        out = nullptr;
        frame++;
      }
    }
    return true;
  }
};
void waitStage(const char *s) {
  for (int i = 0; i < 1500; i++) {
    char line[80]{};
    if (auto f = fopen("stage", "r")) {
      fgets(line, sizeof line, f);
      fclose(f);
    }
    if (!strncmp(line, s, strlen(s)))
      return;
    usleep(10000);
  }
  assert(false);
}
int main() {
  Fake fail;
  fail.fail = 8;
  assert(!boot(fail));
  int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
  assert(fd >= 0 && !bind(fd, reinterpret_cast<const sockaddr *>(&lcd::address),
                          sizeof lcd::address));
  pid_t pid = fork();
  assert(pid >= 0);
  if (!pid) {
    Fake b;
    _exit(run(b, fd));
  }
  waitStage("splash sent");
  waitStage("player timeout");
  lcd::Frame frame{};
  assert(lcd::publish(frame));
  waitStage("live, buttons unavailable");
  frame.buttons = true;
  assert(lcd::publish(frame));
  waitStage("live\n");
  waitStage("player timeout");
  assert(lcd::publish(frame));
  waitStage("live\n");
  usleep(100000);
  kill(pid, SIGTERM);
  waitpid(pid, nullptr, 0);
}
