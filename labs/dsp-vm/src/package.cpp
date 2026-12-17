#include "dsp/rack.hpp"
#include <cctype>
#include <charconv>
#include <set>
#include <sstream>

namespace dsp {
namespace {
using Bytes = std::vector<uint8_t>;
// Avoid linking iostream extraction and the text assembler into the binary
// loader.
struct Fields {
  std::string_view rest;
  std::string_view next() {
    auto begin = rest.find_first_not_of(" \t\r\f\v");
    if (begin == rest.npos)
      return {};
    rest.remove_prefix(begin);
    auto token = rest.substr(0, rest.find_first_of(" \t\r\f\v"));
    rest.remove_prefix(token.size());
    return token;
  }
  bool integer(int &value, bool bus = false) {
    auto s = next();
    if (bus) {
      if (!s.starts_with('b'))
        return false;
      s.remove_prefix(1);
    }
    if (s.empty())
      return false;
    auto end = s.data() + s.size();
    auto result = std::from_chars(s.data(), end, value);
    return result.ec == std::errc{} && result.ptr == end;
  }
};
void push(Bytes &b, uint32_t n) {
  for (int j = 0; j < 4; j++)
    b.push_back(uint8_t(n >> (8 * j)));
}
bool pop(std::span<const uint8_t> &in, std::span<const uint8_t> &field) {
  if (in.size() < 4)
    return false;
  unsigned n = 0;
  for (int j = 0; j < 4; j++)
    n |= unsigned(in[j]) << (8 * j);
  in = in.subspan(4);
  if (n > in.size())
    return false;
  field = in.first(n);
  in = in.subspan(n);
  return true;
}
bool nameOK(const std::string &name) {
  return !name.empty() && name.size() <= 40 &&
         std::all_of(name.begin(), name.end(),
                     [](unsigned char c) {
                       return std::isalnum(c) || c == '_' || c == '-';
                     }) &&
         name != "-";
}
unsigned hash(std::span<const uint8_t> v) {
  uint32_t h = 2166136261u;
  for (auto b : v)
    h = (h ^ b) * 16777619u;
  return h;
}
} // namespace
bool Rack::bind(int b, unsigned size, bool stream) {
  if (b < 0 || b >= Buffers || size > MaxSamples)
    return false;
  auto &v = shared[b];
  if (v.empty())
    streaming[b] = stream;
  if (streaming[b] != stream)
    return false;
  if (v.size() < size) {
    v.resize(size);
    for (auto &part : parts)
      if (part.vm->p.buffers[b].storage != Buffer::Private)
        part.vm->external[b] = v.data();
  }
  return true;
}
bool Rack::add(std::string_view source) { return parse<false>(source, {}); }
bool Rack::loadPackage(std::span<const uint8_t> in) {
  auto bad = [&]() {
    error = "Invalid DVR1 package or checksum";
    return false;
  };
  if (in.size() < 12 || in.size() > MaxFile ||
      std::string_view((const char *)in.data(), 4) != "DVR1")
    return bad();
  auto h = hash(in.first(in.size() - 4));
  for (int i = 0; i < 4; i++)
    if (uint8_t(h >> (8 * i)) != in[in.size() - 4 + i])
      return bad();
  in = in.subspan(4, in.size() - 8);
  std::span<const uint8_t> text;
  if (!pop(in, text))
    return bad();
  return parse<true>({(const char *)text.data(), text.size()}, in);
}
Bytes Rack::package() const {
  Bytes out = {'D', 'V', 'R', '1'};
  push(out, layout.size());
  out.insert(out.end(), layout.begin(), layout.end());
  for (auto &p : parts)
    if (!p.voice) {
      auto code = save(p.vm->p);
      push(out, code.size());
      out.insert(out.end(), code.begin(), code.end());
    }
  push(out, hash(out));
  return out;
}
std::string Rack::manifest() const {
  std::istringstream lines(layout);
  std::string line, out;
  size_t j = 0;
  while (std::getline(lines, line)) {
    out += line + "\n";
    if (line.starts_with("@part ")) {
      while (j < parts.size() && parts[j].voice)
        ++j;
      if (j < parts.size())
        out += disassemble(parts[j++].vm->p);
    }
  }
  return out;
}
template <bool binary>
bool Rack::parse(std::string_view text, std::span<const uint8_t> bytes) {
  auto bad = [&](std::string why) {
    error = std::move(why);
    return false;
  };
  if (text.empty() || text.size() > MaxFile || text.find('\0') != text.npos ||
      layout.size() + text.size() > MaxFile)
    return bad("Invalid rack size");

  std::string line, partName, source, mode;
  size_t first = instruments.size(), start = parts.size();
  size_t local = first, localPart = start;
  if (start)
    layout += "@package\n";
  int group = -1;
  std::set<std::string> seen;
  auto close = [&]() {
    if (partName.empty())
      return true;
    Result result;
    if constexpr (binary) {
      std::span<const uint8_t> field;
      if (!pop(bytes, field))
        return bad("Missing program");
      result = load(field.data(), field.size());
    } else
      result = assemble(source);
    if (!result)
      return bad(partName + " · " + result.error);
    auto program = std::make_shared<const Program>(std::move(result.program));
    int n = group < 0 ? 1 : int(instruments[group].voices.size());
    if (parts.size() + n > MaxParts)
      return bad("At most 64 VM instances");
    allocation += n * (program->inputs + program->outputs) * Frames;
    allocation += n * (bool(program->midiInputs()) + bool(program->midiOutputs())) *
                  program->capacity * sizeof(Message) / sizeof(Sample);
    for (int b = 0; b < Buffers; b++) {
      auto &d = program->buffers[b];
      if (d.storage == Buffer::Private)
        allocation += n * d.size;
      else if (!bind(b, d.size, d.storage == Buffer::Stream))
        return bad("Incompatible persistent and streaming declarations for B" +
                   std::to_string(b));
    }
    if (allocation > MaxSamples * 4)
      return bad("Private sample limit exceeded");
    for (int v = 0; v < n; v++) {
      Part p;
      p.name = partName;
      p.group = group;
      p.voice = v;
      p.definition = definitions;
      p.mix = mode == "mix";
      p.vm = std::make_unique<VM>(program, hz, true);
      for (int b = 0; b < Buffers; b++)
        if (program->buffers[b].storage != Buffer::Private)
          p.vm->external[b] = shared[b].data();
      if (group >= 0) {
        auto &inst = instruments[group];
        p.vm->slot = inst.base + 3 * v;
        p.asleep = !inst.continuous;
      }
      parts.push_back(std::move(p));
    }
    ++definitions;
    source.clear();
    partName.clear();
    return true;
  };
  while (!text.empty()) {
    auto row = text.substr(0, text.find('\n'));
    line.assign(row);
    text.remove_prefix(std::min(row.size() + 1, text.size()));
    if (line.empty() || line[0] != '@') {
      if (!partName.empty() && !binary)
        source += line + "\n";
      else if (line.find_first_not_of(" \t\r") != line.npos && line[0] != ';' &&
               line[0] != '#')
        return bad("Expected @part, @instrument or @track");
      continue;
    }
    if (!close())
      return false;
    if (line == "@package" || line == "@package\r") {
      local = instruments.size();
      localPart = parts.size();
      seen.clear();
      layout += "@package\n";
      continue;
    }
    Fields ls{line};
    auto tag = ls.next();
    std::string name(ls.next());
    if (tag == "@route") {
      // Links are resolved once, within the current package. Only forward
      // edges are allowed here. The public patch matrix lives outside Rack.
      auto dest = ls.next();
      auto split = name.find('.');
      if (split == name.npos || dest.empty() || !ls.next().empty() || routes.size() >= 64)
        return bad("Use @route Part.output Instrument or Part.input after both declarations");
      auto partId = [&](std::string_view key) {
        int result = -1;
        for (size_t j = localPart; j < parts.size(); j++)
          if (parts[j].name == key) {
            if (result >= 0 || parts[j].group >= 0)
              return -1;
            result = int(j);
          }
        return result;
      };
      auto portId = [&](int part, int side, std::string_view key) {
        if (part < 0)
          return 0;
        auto &ports = parts[part].vm->program().ports[side];
        for (size_t i = 0; i < ports.size(); i++)
          if (ports[i] == key)
            return int(i) + 1;
        return 0;
      };
      int from = partId(name.substr(0, split));
      int port = portId(from, 3, name.substr(split + 1));
      if (!port)
        return bad("Unknown MIDI output " + name);
      int to = -1, input = 0;
      auto dot = dest.find('.');
      if (dot != dest.npos) {
        to = partId(dest.substr(0, dot));
        input = portId(to, 2, dest.substr(dot + 1));
        if (!input || to <= from)
          return bad("Expected a later part's MIDI input");
        parts[to].connected |= 1u << input;
      } else {
        for (size_t i = local; i < instruments.size(); i++)
          if (instruments[i].name == dest)
            to = int(i);
        if (to < 0)
          return bad("Unknown destination instrument");
        instruments[to].routed = true;
        batch.reserve(batch.capacity() + parts[from].vm->program().capacity);
      }
      parts[from].staged = true;
      routes.push_back({from, port, to, input});
      layout += line + "\n";
      continue;
    }
    if (!nameOK(name))
      return bad("Invalid declaration name");
    if (tag == "@instrument") {
      Instrument i;
      i.name = name;
      int voices;
      if (!ls.integer(voices) || !ls.integer(i.bus, true) ||
          !ls.integer(i.base))
        return bad("Expected voice count, bN and base");
      auto policy = ls.next();
      if (!ls.integer(i.channel) || !ls.integer(i.source) || voices < 1 ||
          voices > 16 || i.base < 0 || i.base > int(MaxSamples) - 3 * voices ||
          (policy != "oldest" && policy != "drop") || i.channel < 0 ||
          i.channel > 16 || i.source < 0 || i.source > 255 ||
          instruments.size() >= 16 || !seen.insert(name).second)
        return bad("Use @instrument name 1..16 bN base oldest|drop channel "
                   "port [always]");
      if (auto continuous = ls.next(); !continuous.empty()) {
        if (continuous != "always")
          return bad("Unknown instrument flag");
        i.continuous = true;
      }
      if (!bind(i.bus, i.base + 3 * voices, false))
        return bad("Invalid voice bus");
      i.oldest = policy == "oldest";
      i.voices.resize(voices);
      i.held.reserve(128);
      i.pedals.reserve(32);
      instruments.push_back(std::move(i));
    } else if (tag == "@track") {
      std::string edge(ls.next());
      if (name.size() != 2 || name[0] != 'b' || edge.size() < 3 ||
          edge.size() > 4)
        return bad("Use @track bN in0 or out0");
      int b = name[1] - '0', ch = edge.back() - '0';
      edge.pop_back();
      if ((edge != "in" && edge != "out") || ch < 0 || ch >= Channels ||
          !bind(b, Frames, true))
        return bad("Invalid audio track");
      (edge == "in" ? inputBus : outputBus)[ch] = b;
    } else if (tag == "@part") {
      auto target = ls.next();
      mode = ls.next();
      if (target.empty() || (mode != "mix" && mode != "mute"))
        return bad("Use @part name instrument|- mix|mute");
      group = -1;
      if (target != "-") {
        for (size_t n = local; n < instruments.size(); n++)
          if (instruments[n].name == target)
            group = int(n);
        if (group == -1)
          return bad("Unknown instrument " + std::string(target));
      }
      partName = name;
    } else
      return bad("Unknown declaration " + std::string(tag));
    if (auto extra = ls.next(); !extra.empty())
      return bad("Unexpected value " + std::string(extra));
    layout += line + "\n";
  }
  if (!close())
    return false;
  if (start == parts.size() || !bytes.empty())
    return bad("Missing part or trailing data");
  for (size_t i = first; i < instruments.size(); i++)
    if (std::none_of(parts.begin(), parts.end(),
                     [i](auto &p) { return p.group == int(i); }))
      return bad("Instrument needs at least one part");
  return true;
}
} // namespace dsp
