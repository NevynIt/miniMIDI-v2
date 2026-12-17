#include "station.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#ifdef __unix__
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#endif
using namespace mm;
static bool readFile(const char *path, std::string &bytes) {
  if (std::strcmp(path, "-") == 0) {
    bytes.assign(std::istreambuf_iterator<char>(std::cin), {});
    return true;
  }
  std::ifstream file(path, std::ios::binary);
  if (!file) return false;
  bytes.assign(std::istreambuf_iterator<char>(file), {});
  return true;
}
static bool wav(Station &s, const char *path, int seconds) {
  if (seconds < 1 || seconds > 600) return false;
  std::ofstream out(path, std::ios::binary);
  int bytes = seconds * rate * 2;
  auto word = [&](uint32_t x, int n = 4) {
    for (int i = 0; i < n; ++i)
      out.put(char(x >> (8 * i)));
  };
  out << "RIFF";
  word(36 + bytes);
  out << "WAVEfmt ";
  word(16);
  word(1, 2);
  word(1, 2);
  word(rate);
  word(rate * 2);
  word(2, 2);
  word(16, 2);
  out << "data";
  word(bytes);
  float audio[frames];
  auto start = s.now;
  for (int off = 0; off < bytes / 2; off += frames) {
    for (int k = 0; k < 8 && s.step(start + off / 48); k++) {
    }
    s.synth.render(audio);
    for (float sample : audio)
      word(uint16_t(int16_t(std::clamp(sample, -1.f, 1.f) * 32767)), 2);
  }
  return out.good();
}
static void drain(Station &s) {
  auto begin = s.now;
  for (int k = 0; k < 200000 && s.running(0); k++) {
    if (!s.step(s.now)) s.step(s.now + 1);
    if (s.now - begin > 120000) break;
  }
  if (s.running(0)) {
    s.stop(0);
    s.errors++;
  }
  std::cout << s.take(0) << std::flush;
}
#ifdef __unix__
static volatile std::sig_atomic_t interrupt = 0;
static void handle(int) {
  interrupt = 1;
}
static int terminal(Station &s, bool pty) {
  using namespace std::chrono;
  int fd[3] = {STDIN_FILENO, -1, -1};
  int count = pty ? 3 : 1;
  for (int i = 1; i < count; i++) {
    int f = posix_openpt(O_RDWR | O_NONBLOCK | O_NOCTTY);
    if (f < 0 || grantpt(f) || unlockpt(f)) return 2;
    auto name = ptsname(f);
    int other = open(name, O_RDWR | O_NOCTTY);
    termios opts{};
    if (other < 0 || tcgetattr(other, &opts)) return 2;
    cfmakeraw(&opts);
    if (tcsetattr(other, TCSANOW, &opts)) return 2;
    // Keep a peer open so a disconnected reader cannot stall the scheduler.
    std::cerr << "UART" << i - 1 << " " << name << "\n";
    fd[i] = f;
  }
  std::signal(SIGINT, handle);
  bool tty = isatty(0);
  auto start = steady_clock::now();
  uint64_t block = 0;
  bool prompt[3] = {tty, false, false};
  for (;;) {
    if (interrupt) {
      interrupt = 0;
      s.line(0, "\3");
    }
    auto us = uint64_t(duration_cast<microseconds>(steady_clock::now() - start).count());
    bool running = s.step(us / 1000);
    if (us * 48 >= block * 64000) {
      float buf[frames];
      s.synth.render(buf);
      block++;
    }
    for (int i = 0; i < count; i++) {
      auto &p = s.ports[i];
      if (prompt[i] && !p.binary && !s.running(i)) {
        p.write(!p.pending.empty() ? "... " : s.mode(i) == Mode::Shell ? "Lua> " : "miniMIDI> ");
        prompt[i] = false;
      }
      auto &o = p.output;
      if (o.empty()) continue;
      // A stalled USB-side pipe must not hold up the UARTs. Keep each
      // write below PIPE_BUF and poll even for the ordinary console.
      pollfd sink{i ? fd[i] : STDOUT_FILENO, POLLOUT, 0};
      if (poll(&sink, 1, 0) <= 0 || !(sink.revents & POLLOUT)) continue;
      auto n = ::write(sink.fd, o.data(), std::min<size_t>(256, o.size()));
      if (n > 0) {
        o.erase(0, size_t(n));
        if (o.empty()) std::string{}.swap(o);
      }
    }
    pollfd events[3]{};
    for (int i = 0; i < count; i++)
      events[i] = {fd[i], POLLIN, 0};
    if (poll(events, count, running ? 0 : 1) <= 0) continue;
    for (int i = 0; i < count; i++) {
      if (!(events[i].revents & (POLLIN | POLLHUP))) continue;
      char b[128];
      auto n = read(fd[i], b, sizeof b);
      if (!i && n == 0) return 0;
      if (n <= 0) continue;
      auto &c = s.ports[i];
      s.feed(i, View(b, n));
      if (!c.binary && std::memchr(b, '\n', n) && (i || tty)) prompt[i] = true;
    }
  }
}
#endif
int main(int argc, char **argv) {
  Library files;
  Station s(files);
  bool interactive = argc == 1, pty = false;
  for (int i = 1; i < argc; i++) {
    View a = argv[i];
    auto arg = [&]() {
      if (++i >= argc) {
        std::cerr << "missing argument\n";
        std::exit(2);
      }
      return argv[i];
    };
    std::string bytes;
    if (a == "--script") {
      if (!readFile(arg(), bytes)) return 2;
      s.exec(0, bytes);
      drain(s);
    } else if (a == "--eval") {
      s.exec(0, arg());
      drain(s);
    } else if (a == "--cmd") {
      s.line(0, arg());
      drain(s);
    } else if (a == "--image") {
      if (!readFile(arg(), bytes) || !s.restore(bytes)) {
        std::cerr << "invalid image\n";
        return 2;
      }
    } else if (a == "--export") {
      std::ofstream out(arg(), std::ios::binary);
      out << s.synth.live.encode();
      if (!out) return 2;
    } else if (a == "--file") {
      auto target = arg();
      if (!readFile(arg(), bytes) || !files.put(target, bytes)) return 2;
    } else if (a == "--wav") {
      auto name = arg();
      int seconds = std::atoi(arg());
      if (!wav(s, name, seconds)) return 2;
    } else if (a == "--pty") {
      pty = true;
      interactive = true;
    } else if (a == "--interactive")
      interactive = true;
    else if (a == "--batch") {
      std::string line;
      while (std::getline(std::cin, line)) {
        s.line(0, line);
        drain(s);
      }
    } else {
      std::cout << "console [--pty | --interactive | --batch] [--cmd line] [--eval Lua] [--script "
                   "path|-] [--file /sd/name path] [--image path] [--export path] [--wav path seconds]\n";
      return a == "--help" ? 0 : 2;
    }
  }
#ifdef __unix__
  if (interactive) return terminal(s, pty);
#else
  if (interactive) {
    std::string line;
    while (std::getline(std::cin, line)) {
      s.line(0, line);
      drain(s);
    }
  }
#endif
  return s.errors || s.synth.faults ? 1 : 0;
}
