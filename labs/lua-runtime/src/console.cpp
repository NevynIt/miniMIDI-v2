#include "station.hpp"
#if MM_R93
#include "route.hpp"
#endif
#if MM_R69
#include "record.hpp"
#endif
#include <algorithm>
#include <charconv>
#include <cstdio>
#include <new>
#include <utility>
namespace mm {
const char *modeName(Mode m) {
  switch (m) {
  case Mode::Shell:
    return "shell";
  case Mode::Run:
    return "run";
  case Mode::Boot:
    return "boot";
  case Mode::Background:
    return "background";
  default:
    return "closed";
  }
}
static View trim(View s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '\r'))
    s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
    s.remove_suffix(1);
  return s;
}
static View word(View &s) {
  auto i = s.find_first_of(" \t");
  auto w = s.substr(0, i);
  s = trim(s.substr(w.size()));
  return w;
}
static int number(View s) {
  if (s.empty()) return -1;
  int n = -1;
  auto r = std::from_chars(s.data(), s.data() + s.size(), n);
  return r.ec == std::errc{} && r.ptr == s.data() + s.size() ? n : -1;
}
void Port::write(View data) {
  size_t n = std::min(data.size(), txLimit - output.size());
  output.append(data.substr(0, n));
  dropped += data.size() - n;
}
void Port::clearInput() {
  std::string{}.swap(input);
  std::string{}.swap(upload);
  std::string{}.swap(pending);
  overflow = false;
  uploadHex = false;
}
Station::Station(Sources &src) : files(src), bootFile(src.startup()), saveFile(src.settings()) {}
Station::~Station() {
  for (auto &j : jobs)
    j.reset();
}
#if !MM_LUA
Job::~Job() = default;
bool Job::open() {
  return false;
}
bool Job::load(View, bool) {
  return false;
}
void Job::resume() {}
std::string bindings() {
  return "Lua omitted from build\n";
}
#endif
void Job::print(View v) {
  auto &p = station->ports[port];
  if (!p.binary && p.generation == generation) p.write(v);
}
void Station::stop(unsigned id) {
  if (id >= nslots || !jobs[id]) return;
  auto &j = *jobs[id];
  j.print("interrupted\n");
  if (j.mode == Mode::Shell) {
    ports[j.port].clearInput();
    std::string{}.swap(ports[j.port].history);
  }
  jobs[id].reset();
}
void Station::disconnect(int p) {
  if (unsigned(p) >= nports) return;
  if (mode(p) != Mode::Boot) stop(p);
  auto g = ports[p].generation;
  std::destroy_at(&ports[p]);
  std::construct_at(&ports[p]);
  ports[p].generation = g + 1;
}
bool Station::submit(int p, View code, Mode kind, View src) {
  auto &port = ports[p];
  auto fail = [&](View msg) {
    port.write(msg);
    errors++;
    return false;
  };
  if (port.binary) return fail("ERR port in binary mode\n");
  if constexpr (!MM_LUA) return fail("ERR Lua omitted from build\n");
  if (code.size() > sourceLimit) return fail("ERR source too long\n");
  unsigned i = p;
  if (kind == Mode::Background) {
    for (i = nports; i < nslots && jobs[i]; i++) {
    }
    if (i == nslots) return fail("ERR no free background slot\n");
  }
  auto &slot = jobs[i];
  if (slot && (kind != Mode::Shell || slot->mode != kind || slot->co)) return fail("ERR busy\n");
  if (!slot) {
    constexpr View refused = "ERR Lua unavailable or insufficient RAM\n";
    // Avoid charging six unused contexts to the instrument, even in a Lua-enabled build.
    auto &pool = synth.memory;
    if (sizeof(Job) > pool.free()) return fail(refused);
    slot.reset(new (std::nothrow) Job);
    if (!slot) return fail(refused);
    auto &j = *slot;
    j.station = this;
    pool.contexts += sizeof(Job);
    j.mode = kind;
    j.id = i;
    j.port = p;
    j.generation = port.generation;
    j.name = src;
    j.cwd = port.cwd;
    j.limit = limits.perState;
    if (kind == Mode::Boot) {
      if (pool.free() >= sizeof(Settings)) j.staged.reset(new (std::nothrow) Settings(synth.live));
      if (!j.staged) {
        slot.reset();
        return fail(refused);
      }
      pool.contexts += sizeof(Settings);
    }
    if (!j.open()) {
      slot.reset();
      return fail(refused);
    }
  }
  port.touched = now;
  if (kind == Mode::Shell && code.empty()) return true;
  bool ok = slot->load(code, kind == Mode::Shell);
  if (slot->mode == Mode::Closed) slot.reset();
  return ok;
}
bool Station::exec(int p, View code, Mode mode, View source) {
  if (unsigned(p) >= nports || mode == Mode::Closed) return false;
  return submit(p, code, mode, source);
}
bool Station::busy() const {
  for (auto &j : jobs)
    if (j && j->co) return true;
  return false;
}
bool Station::step(uint64_t ms) {
  now = std::max(now, ms);
  if (!openMask) return false;
  // One runnable job per turn. Native-only ports have no Lua state to poll.
  for (int p = 0; p < nports; p++) {
    auto &c = ports[p];
    if (c.timeout && mode(p) == Mode::Shell && !running(p) && now - c.touched >= c.timeout) {
      stop(p);
      c.write("idle timeout\n");
    }
  }
  for (int n = 0; n < nslots; n++) {
    auto &j = jobs[cursor++ % nslots];
    if (j && j->co && now >= j->wake) {
      j->resume();
      if (j->mode == Mode::Closed) j.reset();
      synth.prepare();
      return true;
    }
  }
  return false;
}
std::string Station::take(int p) {
  if (unsigned(p) >= nports) return {};
  auto &out = ports[p].output;
  return std::exchange(out, {});
}
std::string Station::status() const {
  auto &m = synth.memory;
  char line[256];
  std::snprintf(line, sizeof line,
                "Lua %zu B | peak %zu | stack %zu | contexts %zu | delay %zu | free %zu | voices %u | "
                "blocks %llu | errors %u\n",
                m.lua, m.peak, m.stack, m.contexts, m.audio, m.free(), synth.active(),
                (unsigned long long)synth.blocks, errors);
  std::string s = line;
  for (auto &j : jobs)
    if (j) {
      std::snprintf(line, sizeof line, "#%u %s %zu B | %u turns | ", j->id, modeName(j->mode), j->used,
                    j->turns);
      s += line;
      s += j->name;
      s += '\n';
    }
  for (int i = 0; i < nports; i++)
    if (ports[i].dropped)
      s += "port " + std::to_string(i) + " dropped " + std::to_string(ports[i].dropped) + " bytes\n";
  return s;
}
void Station::panic() {
#if MM_R93
  if (routes) routes->stopped(true);
#endif
  synth.panic();
#if MM_R69
  recording::owner().panic();
#endif
}
void Station::resumeInput() {
#if MM_R93
  if (routes) routes->stopped(false);
#endif
#if MM_R86
  if (synth.controls) synth.controls->stopped(false);
#endif
#if MM_R69
  recording::owner().resumeInput();
#endif
}
bool Station::restore(View data) {
  auto candidate = std::make_unique<Settings>();
  if (!candidate->decode(data)) return false;
  synth.live = std::move(*candidate);
  return synth.prepare();
}
void Station::boot(int p, View file) {
  if (unsigned(p) >= nports) return;
  for (auto &j : jobs)
    j.reset();
  synth.panic();
  synth.reserveDelay(0);
  synth.live = std::move(*std::make_unique<Settings>());
  synth.prepare();
  for (auto &c : ports) {
    c.clearInput();
    c.binary = false;
    std::string{}.swap(c.history);
    std::string{}.swap(c.bytes);
  }
  auto &c = ports[p];
  View data;
  if (files.read(saveFile, data) && !restore(data)) {
    c.write("ERR invalid saved settings, using defaults\n");
    errors++;
  }
  if constexpr (!MM_LUA) {
    c.write("ready without Lua\n");
    return;
  }
  auto path = file == "boot.lua" ? bootFile : resolve(c.cwd, file);
  if (files.read(path, data))
    submit(p, data, Mode::Boot, path);
  else
    c.write("ready without startup script\n");
}
void Station::line(int p, View raw) {
  if (unsigned(p) >= nports) return;
  auto &c = ports[p];
  if (c.binary) return;
  c.touched = now;
  auto err = [&](View s) {
    errors++;
    c.write("ERR ");
    c.write(s);
    c.write("\n");
  };
  if (raw.size() > sourceLimit) {
    c.clearInput();
    err("line too long");
    return;
  }
  if (raw == "\3") {
    stop(p);
    c.clearInput();
    return;
  }
  if (!c.upload.empty()) {
    if (raw == ".abort") {
      c.clearInput();
      c.write("aborted\n");
      return;
    }
    if (raw == ".end") {
      if (files.put(c.upload, c.pending))
        c.write("saved\n");
      else
        err("write refused");
      c.clearInput();
      return;
    }
    if (c.uploadHex) {
      int first = -1;
      for (unsigned char b : raw) {
        if (b == ' ' || b == '\t') continue;
        int d = b >= '0' && b <= '9'                 ? b - '0'
                : (b | 32) >= 'a' && (b | 32) <= 'f' ? (b | 32) - 'a' + 10
                                                     : -1;
        if (d < 0 || c.pending.size() == sourceLimit) {
          c.clearInput();
          err("bad hex or size limit");
          return;
        }
        if (first < 0)
          first = d;
        else {
          c.pending += char(first * 16 + d);
          first = -1;
        }
      }
      if (first >= 0) {
        c.clearInput();
        err("incomplete hex byte");
      }
      return;
    }
    if (c.pending.size() + raw.size() + 1 > sourceLimit) {
      c.clearInput();
      err("upload too long");
      return;
    }
    if (raw.starts_with("..")) raw.remove_prefix(1);
    c.pending += raw;
    c.pending += '\n';
    return;
  }
  View s = trim(raw);
  if (s.empty()) return;
  if (mode(p) == Mode::Shell && s == "exit") {
    jobs[p].reset();
    c.clearInput();
    std::string{}.swap(c.history);
    c.write("closed\n");
    return;
  }
  if (mode(p) == Mode::Shell && s == "history") {
    c.write(c.history);
    return;
  }
  bool direct = s.front() == ':';
  if (direct) {
    s.remove_prefix(1);
    s = trim(s);
  }
#if MM_R69
  // Allocate on first Lua line. The native escape always works without a VM.
  if (!direct && mode(p) == Mode::Closed && s != "lua" && s != "help" && s != "?" &&
      !s.starts_with("eval ") && s != "exit") {
    if (!exec(p, {}, Mode::Shell)) return;
  }
#endif
  if (mode(p) == Mode::Shell && !direct && s != "help" && s != "?") {
    if (running(p)) {
      err("busy, interrupt with Ctrl-C");
      return;
    }
    if (s.size() < 1024) {
      if (c.history.size() + s.size() >= 1024) c.history.clear();
      c.history += s;
      c.history += '\n';
    }
    std::string src = std::move(c.pending);
    c.pending.clear();
    if (s.starts_with("?"))
      src += "print(" + std::string(s.substr(1)) + ")";
    else {
      src += raw;
      src += '\n';
    }
    exec(p, src, Mode::Shell);
    return;
  }
  View cmd = word(s);
  auto path = [&]() { return resolve(c.cwd, s); };
  if (cmd == "help" || cmd == "?")
    c.write("lua  ?expr  exit  history  :native  Ctrl-C\nstatus  shells  stop ID  panic  timeout ms  "
            "bindings\nls [folder]  cd path  pwd  show path  upload|uploadhex path (.end/.abort)  delete "
            "path\nrun path  start path  eval code  save [file]  load [file]  boot [script]\nuart 0|1 "
            "console|binary  delay samples  note key velocity\n");
  else if (cmd == "status" || cmd == "shells" || cmd == "tasks")
    c.write(status());
  else if (cmd == "panic") {
    panic();
    c.write("silenced\n");
#if MM_R69 || MM_R86
  } else if (cmd == "resume") {
    resumeInput();
    c.write("resumed\n");
#endif
  } else if (cmd == "stop") {
    auto n = number(s);
    if (unsigned(n) >= nslots || !jobs[n])
      err("unknown slot");
    else {
      stop(n);
      c.write("stopped\n");
    }
  } else if (cmd == "timeout") {
    int t = number(s);
    if (t < 0)
      err("milliseconds required");
    else {
      c.timeout = t;
      c.write("ok\n");
    }
  } else if (cmd == "lua") {
    if (exec(p, s, Mode::Shell) && s.empty()) c.write("Lua ready\n");
  } else if (cmd == "eval")
    exec(p, s);
  else if (cmd == "bindings")
    c.write(bindings());
  else if (cmd == "pwd") {
    c.write(c.cwd);
    c.write("\n");
  } else if (cmd == "ls" || cmd == "scripts" || cmd == "cd") {
    std::vector<Listing> entries;
    if (!files.list(path(), entries))
      err("unknown folder");
    else if (cmd == "cd") {
      c.cwd = path();
      if (jobs[p]) jobs[p]->cwd = c.cwd;
      c.write(c.cwd);
      c.write("\n");
    } else
      for (auto &item : entries) {
        c.write(item.name);
        c.write(item.folder ? "/\n" : "\n");
      }
  } else if (cmd == "upload" || cmd == "uploadhex") {
    if (s.empty() || path().empty() || running(p))
      err("need a path and idle port");
    else {
      c.pending.clear();
      c.upload = path();
      c.uploadHex = cmd == "uploadhex";
      c.write(c.uploadHex ? "paste hex, end with .end\n" : "paste source, end with .end\n");
    }
  } else if (cmd == "delete") {
    if (files.remove(path()))
      c.write("deleted\n");
    else
      err("delete refused");
  } else if (cmd == "save") {
    if (files.put(s.empty() ? saveFile : path(), synth.live.encode()))
      c.write("saved\n");
    else
      err("write refused");
  } else if (cmd == "run" || cmd == "start" || cmd == "show" || cmd == "load") {
    View data;
    auto key = cmd == "load" && s.empty() ? saveFile : path();
    if (!files.read(key, data))
      err("file not found");
    else if (cmd == "show") {
      c.write(data);
      c.write("\n");
    } else if (cmd == "load") {
      if (restore(data))
        c.write("loaded\n");
      else
        err("invalid settings");
    } else if (exec(p, data, cmd == "run" ? Mode::Run : Mode::Background, key) && cmd == "start")
      c.write("started\n");
  } else if (cmd == "boot")
    boot(p, s.empty() ? "boot.lua" : s);
  else if (cmd == "delay") {
    int count = number(s);
    if (count < 0 || !synth.reserveDelay(count))
      err("delay unavailable");
    else
      c.write("ok\n");
  } else if (cmd == "note") {
    int k = number(word(s)), v = number(s);
    if (unsigned(k) > 127 || unsigned(v) > 127)
      err("note key velocity");
    else {
      synth.note(k, v);
      c.write("ok\n");
    }
  } else if (cmd == "uart") {
    int u = number(word(s));
    if (unsigned(u) > 1 || (s != "binary" && s != "console"))
      err("uart 0|1 console|binary");
    else {
      disconnect(u + 1);
      ports[u + 1].binary = s == "binary";
      if (!c.binary) c.write("ok\n");
    }
  } else
    err("unknown command, try help");
}
void Station::feed(int p, View bytes) {
  if (unsigned(p) >= nports) return;
  auto &c = ports[p];
  for (char b : bytes) {
    if (c.binary) {
      if (c.bytes.size() < txLimit)
        c.bytes += b;
      else
        c.dropped++;
    } else if (b == 3) {
      line(p, "\3");
    } else if (b == '\n' || b == '\r') {
      if (c.overflow) {
        c.clearInput();
        c.write("ERR input overflow\n");
      } else if (!c.input.empty()) {
        auto in = std::exchange(c.input, {});
        line(p, in);
      }
    } else if (b == 8 || b == 127) {
      if (!c.input.empty()) c.input.pop_back();
    } else if (c.input.size() < sourceLimit)
      c.input += b;
    else
      c.overflow = true;
  }
}
} // namespace mm
