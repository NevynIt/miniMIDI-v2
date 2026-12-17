#pragma once
#include <map>
#include <string>
#include <string_view>
#include <vector>
namespace mm {
using View = std::string_view;
struct Entry {
  View path, bytes;
};
struct Listing {
  std::string name;
  size_t size;
  bool folder;
};
// Paths are absolute and canonical. Borrowed bytes remain valid until mutation.
struct Sources {
  // The host chooses boot paths. A provider may expose entirely different folders.
  virtual View startup() const { return "/boot.lua"; }
  virtual View settings() const { return "/active.mml"; }
  virtual ~Sources() = default;
  virtual bool read(View, View &bytes) const = 0;
  virtual bool put(View, View bytes) = 0;
  virtual bool remove(View) = 0;
  virtual bool list(View folder, std::vector<Listing> &out) const = 0;
};
std::string resolve(View cwd, View path);
View asset(View name);
class Library final : public Sources {
  std::map<std::string, std::string, std::less<>> files;
  size_t capacity, used = 0;

public:
  explicit Library(size_t bytes = 1024 * 1024) : capacity(bytes) {}
  View startup() const override { return "/sd/boot.lua"; }
  View settings() const override { return "/sd/active.mml"; }
  bool read(View, View &) const override;
  bool put(View, View) override;
  bool remove(View) override;
  bool list(View, std::vector<Listing> &) const override;
  auto const &changes() const { return files; }
};
} // namespace mm
