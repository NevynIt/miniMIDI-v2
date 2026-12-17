#include "storage.hpp"
#include <algorithm>
namespace mm {
static constexpr Entry embedded[] = {
#include "assets.inc"
};
View asset(View name) {
  for (auto &e : embedded)
    if (e.path.substr(7) == name) return e.bytes;
  return {};
}
std::string resolve(View cwd, View path) {
  if (path.size() > 240 || cwd.size() > 240) return {};
  std::string s(path.starts_with("/") ? "" : cwd);
  if (s == "/") s.clear();
  while (!path.empty()) {
    auto cut = path.find('/');
    View part = path.substr(0, cut);
    if (part == "..") {
      if (s.empty()) return {};
      s.resize(s.rfind('/'));
    } else if (!part.empty() && part != ".") {
      for (unsigned char c : part)
        if (c < 32 || c == '\\' || c == 127) return {};
      s += '/';
      s += part;
    }
    path.remove_prefix(cut == View::npos ? path.size() : cut + 1);
  }
  if (s.size() > 240) return {};
  return s.empty() ? "/" : s;
}
bool Library::read(View path, View &out) const {
  for (auto &e : embedded)
    if (e.path == path) {
      out = e.bytes;
      return true;
    }
  auto it = files.find(path);
  if (it == files.end()) return false;
  out = it->second;
  return true;
}
bool Library::put(View path, View data) {
  if (!path.starts_with("/sd/") || resolve("/", path) != path || data.size() > capacity) return false;
  for (auto &[p, v] : files)
    if ((p.starts_with(path) && p.size() > path.size() && p[path.size()] == '/') ||
        (path.starts_with(p) && path.size() > p.size() && path[p.size()] == '/'))
      return false;
  auto it = files.find(path);
  size_t cost = used + data.size() + (it == files.end() ? path.size() + 48 : 0);
  if (it != files.end()) cost -= it->second.size();
  if (cost > capacity) return false;
  files[std::string(path)] = std::string(data);
  used = cost;
  return true;
}
bool Library::remove(View path) {
  auto i = files.find(path);
  if (i == files.end()) return false;
  used -= path.size() + i->second.size() + 48;
  files.erase(i);
  return true;
}
bool Library::list(View path, std::vector<Listing> &out) const {
  out.clear();
  if (path == "/") {
    out = {{"flash", 0, true}, {"sd", 0, true}};
    return true;
  }
  std::string prefix(path);
  prefix += '/';
  auto add = [&](View p, View bytes) {
    if (!p.starts_with(prefix)) return;
    View part = p.substr(prefix.size());
    auto slash = part.find('/');
    if (slash != View::npos) {
      part = part.substr(0, slash);
      for (auto &l : out)
        if (l.name == part) return;
    }
    out.push_back({std::string(part), slash == View::npos ? bytes.size() : 0, slash != View::npos});
  };
  for (auto &e : embedded)
    add(e.path, e.bytes);
  for (auto &[p, b] : files)
    add(p, b);
  return path == "/sd" || path == "/flash" || !out.empty();
}
} // namespace mm
