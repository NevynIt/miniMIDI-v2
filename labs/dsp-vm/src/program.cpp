#include "dsp/program.hpp"
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <limits>
#include <set>
#include <sstream>
#include <unordered_map>

namespace dsp {
using namespace std;
int Program::entry(string_view name) const {
  for (auto &l : labels)
    if (l.name == name)
      return int(l.pc);
  return -1;
}

static bool identifier(string_view s) {
  if (s.empty() || s.size() > 40 || isdigit((unsigned char)s.front()))
    return false;
  for (unsigned char c : s)
    if (!((c >= 'a' && c <= 'z') || isdigit(c) || c == '_'))
      return false;
  return true;
}
static bool number(const string &s, double &v) {
  char *end = nullptr;
  v = strtod(s.c_str(), &end);
  return !s.empty() && end == s.data() + s.size() && isfinite(v);
}
static int indexOf(const string &s, string_view prefix, int limit) {
  if (!s.starts_with(prefix) || s.size() <= prefix.size())
    return -1;
  int n = 0;
  for (size_t i = prefix.size(); i < s.size(); ++i) {
    if (!isdigit((unsigned char)s[i]))
      return -1;
    n = n * 10 + s[i] - '0';
    if (n >= limit)
      return -1;
  }
  return n;
}
static int regId(const string &s) {
  if (s == "x")
    return X;
  if (s == "y")
    return Y;
  if (s == "out")
    return Out;
  return indexOf(s, "r", RegCount);
}
static int bufferId(const string &s) {
  int n = indexOf(s, "in", Channels);
  if (n >= 0)
    return Input + n;
  n = indexOf(s, "out", Channels);
  if (n >= 0)
    return Output + n;
  return indexOf(s, "b", Buffers);
}
static string bufferName(int id) {
  if (id >= Output)
    return "out" + to_string(id - Output);
  if (id >= Input)
    return "in" + to_string(id - Input);
  return "b" + to_string(id);
}
static string regName(int id) {
  if (id == X)
    return "x";
  if (id == Y)
    return "y";
  if (id == Out)
    return "out";
  return string("r") + to_string(id);
}
static double signalNumber(Sample v) {
#if DSP_FIXED
  return double(v) / one;
#else
  return v;
#endif
}
static string decimal(double v) {
  ostringstream os;
  os << setprecision(17) << v;
  return os.str();
}
static bool validArg(const Program &p, char type, int v) {
  bool reg = v <= Out;
  bool lit = v >= Constants && size_t(v - Constants) < p.literals.size();
  switch (type) {
  case 'm':
    return v <= RegCount - MidiFields;
  case 'r':
    return reg;
  case 'v':
    return reg || (lit && isfinite(decode(fromWord(p.literals[v - Constants]))) &&
                   std::abs(decode(fromWord(p.literals[v - Constants]))) <= 1);
  case 'n':
    return reg || (lit && p.literals[v - Constants] <= UINT32_MAX);
  case 'p':
    return v < RegCount && p.regs[v].kind == "param";
  case 'f':
    return v <= RegCount - 4;
  case 'k':
    return v <= RegCount - 5;
  case 'i':
    return v < 8;
  case 'd':
    if (v >= Constants)
      return v - Constants < RegCount;
    [[fallthrough]];
  case 'b':
  case 'w':
    if (v < Buffers)
      return p.buffers[v].size && (type != 'w' || p.buffers[v].table.empty());
    if (v < Output)
      return type != 'w' && v < Input + p.inputs;
    return v < Output + p.outputs;
  case 'o':
    return v < p.outputs;
  case 'h':
    return v < p.inputs;
  case 'u':
    return native(v) != nullptr;
  default:
    return false;
  }
}
// Descriptors also define which operands are written. A parameter is owned
// by the external control path, even when it overlaps a DSP history range.
int writes(Op op, int operand) {
  switch (op) {
  case Op::mload:
  case Op::make:
    return operand == 0 ? MidiFields : 0;
  case Op::mcount:
  case Op::mroom:
  case Op::mfailed:
  case Op::mmatch:
  case Op::mread:
  case Op::mpeek:
  case Op::to7:
  case Op::from7:
  case Op::ult:
    return operand == 0;
  case Op::adsr:
    return operand == 0 ? 4 : 0;
  case Op::decay:
  case Op::mulcarry:
    return operand == 0 || operand == 2;
  case Op::adv:
  case Op::inc:
  case Op::dec:
  case Op::iadd:
  case Op::isub:
  case Op::idiv:
  case Op::imul:
  case Op::shl:
  case Op::shr:
  case Op::band:
  case Op::abs:
  case Op::clip:
  case Op::wrap:
  case Op::frame:
  case Op::size:
  case Op::mov:
  case Op::lit:
  case Op::add:
  case Op::sub:
  case Op::mul:
  case Op::read:
  case Op::sample:
  case Op::slot:
  case Op::note:
  case Op::tune:
    return operand == 0;
  case Op::native:
    return operand == 1;
  case Op::next:
  case Op::noise:
    return operand < 2;
  case Op::coeff:
    return operand == 0 ? 5 : 0;
  case Op::filter:
    return operand == 0 ? 1 : operand == 1 ? 4 : 0;
  case Op::biquad:
    return operand == 1 ? 4 : 0;
  default:
    return 0;
  }
}
string validate(const Program &p) {
  if (p.inputs < 0 || p.inputs > Channels || p.outputs < 0 || p.outputs > Channels)
    return "Invalid channel layout";
  if (p.code.empty() || p.code.size() > MaxCode || p.lines.size() != p.code.size() ||
      p.literals.size() > 128 || p.labels.size() > MaxCode)
    return "Invalid program size";
  if (p.entry("sample") < 0 && p.entry("block") < 0 && p.entry("postblock") < 0)
    return "Expected sample:, block: or postblock:";
  set<string> names;
  auto declare = [&](const string &s) {
    return identifier(s) && regId(s) < 0 && bufferId(s) < 0 && names.insert(s).second;
  };
  if (!p.capacity || p.capacity > 128)
    return "Invalid MIDI capacity";
  if ((!p.ports[0].empty() || !p.ports[1].empty() || p.midiInputs() || p.midiOutputs()) &&
      (int(p.ports[0].size()) != p.inputs || int(p.ports[1].size()) != p.outputs))
    return "Named audio ports disagree with channel layout";
  for (auto &side : p.ports) {
    if (side.size() > Channels)
      return "Too many ports";
    for (auto &name : side)
      if (!declare(name))
        return "Invalid or duplicate port " + name;
  }
  for (auto &r : p.regs) {
    if (r.kind.empty()) {
      if (!r.name.empty())
        return "Invalid register";
      continue;
    }
    if (!declare(r.name))
      return "Invalid or duplicate name " + r.name;
    if (!isfinite(r.initial) || !isfinite(r.low) || !isfinite(r.high))
      return "Non-finite register";
    if (r.kind == "param") {
      if (r.low >= r.high || r.high - r.low < 1e-12 || abs(r.low) > 1e9 || abs(r.high) > 1e9 ||
          r.initial < r.low || r.initial > r.high || r.cc < -1 || r.cc > 127 || !identifier(r.unit))
        return "Invalid parameter " + r.name;
      if (r.curve < -2 || r.curve >= Buffers || (r.curve == -2 && r.low < 1e-12))
        return "Invalid control curve";
      if (r.curve >= 0) {
        const auto &table = p.buffers[r.curve].table;
        if (table.size() < 2 ||
            std::any_of(table.begin(), table.end(), [](auto v) { return v < 0; }))
          return "Curve requires a table of 2 or more fractions in 0..1";
      }
    } else if (r.kind == "index") {
      if (r.initial < 0 || r.initial > UINT32_MAX || trunc(r.initial) != r.initial)
        return "Invalid index";
    } else if ((r.kind != "state" && r.kind != "meter") || abs(r.initial) > 1)
      return "Invalid state";
  }
  unsigned total = 0;
  for (auto &b : p.buffers) {
    if (b.storage > Buffer::Stream ||
        (b.storage != Buffer::Private && (!b.size || !b.table.empty())) ||
        (b.storage == Buffer::Stream && b.size != Frames))
      return "Invalid shared buffer";
    if (!b.size && b.name.empty() && b.table.empty())
      continue;
    if (!declare(b.name) || !b.size || b.size > MaxSamples - total ||
        (!b.table.empty() && b.table.size() != b.size))
      return "Invalid buffer or sample limit exceeded";
    total += b.size;
    for (auto v : b.table)
      if (!isfinite(decode(v)) || abs(decode(v)) > 1)
        return "Bad table sample";
  }
  set<string> labels;
  for (auto &l : p.labels)
    if (!identifier(l.name) || !labels.insert(l.name).second || l.pc >= p.code.size())
      return "Bad label " + l.name;
  for (unsigned pc = 0; pc < p.code.size(); pc++) {
    auto i = p.code[pc];
    string err = "Line " + to_string(p.lines[pc]) + ": ";
    if (i.op >= Op::Count)
      return err + "Unknown opcode";
    if ((i.op == Op::emit || i.op == Op::mpoke || i.op == Op::mpeek) && !p.midiOutputs())
      return err + "Declare a MIDI output";
    if ((i.op == Op::mload || i.op == Op::mread) && !p.midiInputs())
      return err + "Declare a MIDI input";
    auto spec = specs[int(i.op)];
    if ((i.op == Op::mulcarry || i.op == Op::decay) && (i.a == i.c || i.b == i.c))
      return err + "Use a separate residual register";
    if (i.op == Op::decay && (i.b >= RegCount || p.regs[i.b].unit != "t60" ||
                              p.regs[i.b].low < 0.05 || p.regs[i.b].high > 60))
      return err + "DECAY needs a t60 parameter in 0.05..60 seconds";
    if (i.op == Op::native) {
      auto *k = native(i.a);
      if (k && k->bank) {
        auto fields = k->bank->fields;
        if (i.c + fields.size() > RegCount || (i.b >= i.c && i.b < i.c + fields.size()))
          return err + "Invalid group range or overlapping destination";
        auto &first = p.regs[i.c].name;
        auto suffix = std::string("_") + fields.front().name;
        if (!first.ends_with(suffix) || first.size() <= suffix.size())
          return err + "Expected .group of type " + string(k->bank->name);
        auto prefix = first.substr(0, first.size() - suffix.size()) + "_";
        for (auto &field : fields) {
          auto &r = p.regs[i.c + (&field - fields.data())];
          if (r.kind != (field.index ? "index" : "state") || r.name != prefix + field.name)
            return err + "Expected group field " + prefix + field.name;
        }
      }
    }
    if (i.op == Op::adsr) {
      if (i.c > RegCount - 4)
        return err + "ADSR needs four parameters";
      for (int k = 0; k < 4; ++k) {
        auto &r = p.regs[i.c + k];
        if (r.kind != "param" || r.low < 0 || r.high > (k == 2 ? 1 : 60))
          return err + "Expected ADSR times in seconds and sustain in 0..1";
      }
    }
    int args[] = {i.a, i.b, i.c};
    for (int n = 0; spec.args[n]; n++) {
      char k = spec.args[n];
      if (k == 'j') {
        if (size_t(target(i)) >= p.code.size() ||
            none_of(p.labels.begin(), p.labels.end(),
                    [&](auto &l) { return int(l.pc) == target(i); }))
          return err + "Invalid jump";
      } else if (!validArg(p, k, args[n]))
        return err + "Invalid operand " + to_string(n + 1) + " for " + spec.name;
      for (int j = 0; j < writes(i.op, n); j++) {
        int dest = args[n] + j;
        if (dest < RegCount && p.regs[dest].kind == "param")
          return err + "Cannot write a control input";
      }
    }
  }
  return {};
}
struct Row {
  unsigned line;
  vector<string> tokens;
};
static int musicalLiteral(const string &name) {
  if (name.size() < 2)
    return -1;
  auto pos = string_view("c d ef g a b").find(name[0]);
  if (pos == string_view::npos)
    return -1;
  int delta = name[1] == 's' ? 1 : name[1] == 'b' ? -1 : 0;
  auto octave = name.substr(delta ? 2 : 1);
  int n = octave == "-1" ? -1 : indexOf(octave, "", 10);
  if (n < 0 && octave != "-1")
    return -1;
  int v = 12 * (n + 1) + int(pos) + delta;
  return v >= 0 && v <= 127 ? v : -1;
}
Result assemble(string_view text) {
  static const unordered_map<string, int> midiTypes{
      {"notes", 1},      {"attack", 2},         {"release", 3},
      {"note_off", 128}, {"note_on", 144},      {"pressure", 160},
      {"cc", 176},       {"program", 192},      {"channel_pressure", 208},
      {"bend", 224},     {"quarter", 241},      {"position", 242},
      {"song", 243},     {"tune_request", 246}, {"end_sysex", 247},
      {"clock", 248},    {"start", 250},        {"continue", 251},
      {"stop", 252},     {"sense", 254},        {"reset", 255}};
  Program p;
  unsigned line = 0;
  auto fail = [&](string why) -> Result { return {{}, "Line " + to_string(line) + ": " + why}; };
  if (text.size() > MaxFile || text.find('\0') != string_view::npos)
    return fail("Invalid source size or NUL");
  unordered_map<string, int> regs, bufs;
  vector<Row> rows;
  bool named = false, legacy = false;
  unordered_map<string, int> ports;
  struct Loop {
    string group, top, end;
  };
  vector<Loop> loops;
  vector<pair<unsigned, string>> inputNames;
  // Lower shorthand before relocation. Bind scratch words only after seeing
  // all explicit register uses, including aliases and declarations below code.
  vector<string> temps;
  auto temp = [&]() {
    temps.push_back("__scratch" + to_string(temps.size()));
    return temps.back();
  };
  string cmp;
  auto compare = [&]() {
    if (cmp.empty())
      cmp = temp();
    return cmp;
  };
  auto push = [&](vector<string> args) { rows.push_back({line, std::move(args)}); };
  auto label = [&](string name) { p.labels.push_back({name, unsigned(rows.size())}); };
  auto branch = [&](const string &op, string a, string b, string dest) {
    string c = compare();
    if (op == "jlt" || op == "jge")
      push({"ult", c, a, b});
    else {
      push({"lit", c, a});
      push({"isub", c, b});
    }
    push({op == "jeq" || op == "jge" ? "jz" : "jnz", c, dest});
  };
  istringstream input{string(text)};
  string s;
  while (getline(input, s)) {
    if (++line > 65535 || s.size() > MaxFile)
      return fail("Source limit exceeded");
    s = s.substr(0, s.find_first_of(";#"));
    for (char &c : s)
      c = c == ',' ? ' ' : char(tolower((unsigned char)c));
    istringstream ls(s);
    vector<string> t;
    while (ls >> s) {
      if (t.size() >= MaxSamples + 3 || s.size() > 64)
        return fail("Too many operands or token too long");
      t.push_back(s);
    }
    if (t.empty())
      continue;
    if (t[0].back() == ':') {
      t[0].pop_back();
      p.labels.push_back({t[0], unsigned(rows.size())});
      if (p.labels.size() > MaxCode)
        return fail("Too many labels");
      t.erase(t.begin());
      if (t.empty())
        continue;
    }
    auto cmd = t[0];
    if (cmd.empty())
      return fail("Missing opcode");
    if (cmd[0] != '.') {
      if (t.size() > 4)
        return fail("Too many operands");
      if (rows.size() >= MaxCode)
        return fail("Too many instructions");
      if (cmd == "each" && (t.size() == 3 || t.size() == 4)) {
        auto id = to_string(rows.size());
        Loop loop{t[1], "__each" + id, "__end" + id};
        if (any_of(loops.begin(), loops.end(), [&](auto &v) { return v.group == loop.group; }))
          return fail("Use a separate message for nested each");
        loops.push_back(loop);
        auto cursor = temp(), test = compare();
        push({"lit", cursor, "0"});
        label(loop.top);
        push({"mcount", test});
        push({"isub", test, cursor});
        push({"jz", test, loop.end});
        push({"mload", t[1], cursor});
        push({"inc", cursor});
        if (t[2] != "*") {
          inputNames.emplace_back(line, t[2]);
          branch("jne", t[1] + ".port", t[2], loop.top);
        }
        if (t.size() == 4) {
          if (!midiTypes.contains(t[3]))
            return fail("Unknown MIDI filter");
          push({"mmatch", test, t[1], to_string(midiTypes.at(t[3]))});
          push({"jz", test, loop.top});
        }
      } else if (cmd == "end" && t.size() == 1) {
        if (loops.empty())
          return fail("Unexpected end");
        push({"jmp", loops.back().top});
        label(loops.back().end);
        loops.pop_back();
      } else if ((cmd == "jeq" || cmd == "jne" || cmd == "jlt" || cmd == "jge") && t.size() == 4)
        branch(cmd, t[1], t[2], t[3]);
      else {
        if (cmd == "make" && t.size() == 4 && midiTypes.contains(t[2]))
          t[2] = to_string(midiTypes.at(t[2]));
        push(std::move(t));
      }
      continue;
    }
    if ((cmd == ".in" || cmd == ".out") && t.size() == 3) {
      if (legacy || (t[1] != "midi" && t[1] != "audio"))
        return fail("Use .in/.out audio|midi name without .io");
      named = true;
      auto &port = p.ports[2 * (t[1] == "midi") + (cmd == ".out")];
      if (port.size() >= Channels)
        return fail("At most eight ports per kind and direction");
      port.push_back(t[2]);
      ports[t[2]] = int(port.size()) - (t[1] == "audio");
      p.inputs = p.ports[0].size();
      p.outputs = p.ports[1].size();
    } else if (cmd == ".capacity" && t.size() == 2) {
      p.capacity = indexOf(t[1], "", 129);
    } else if (cmd == ".io" && t.size() == 3) {
      if (named)
        return fail("Use named ports or .io");
      legacy = true;
      p.inputs = indexOf(t[1], "", Channels + 1);
      p.outputs = indexOf(t[2], "", Channels + 1);
    } else if (((cmd == ".buffer" || cmd == ".shared") && t.size() == 4) ||
               (cmd == ".stream" && t.size() == 3) || (cmd == ".table" && t.size() >= 4)) {
      int id = indexOf(t[2], "b", Buffers);
      if (id < 0 || !p.buffers[id].name.empty())
        return fail("Expected unused B0..B7");
      Buffer &b = p.buffers[id];
      b.name = t[1];
      bufs[t[1]] = id;
      if (cmd != ".table") {
        b.storage = cmd == ".shared"   ? Buffer::Shared
                    : cmd == ".stream" ? Buffer::Stream
                                       : Buffer::Private;
        b.size = cmd == ".stream" ? Frames : indexOf(t[3], "", MaxSamples + 1);
      } else {
        for (size_t k = 3; k < t.size(); k++) {
          double v;
          if (!number(t[k], v) || abs(v) > 1)
            return fail("Table value outside -1..1");
          b.table.push_back(encode(v));
        }
        b.size = b.table.size();
      }
    } else if (cmd == ".alias" && t.size() == 3) {
      int id = regId(t[2]);
      if (regs.size() > 512 || id < 0 || !identifier(t[1]) || regId(t[1]) >= 0 ||
          !regs.emplace(t[1], id).second)
        return fail("Invalid alias");
    } else if ((cmd == ".param" && (t.size() == 8 || t.size() == 9)) ||
               ((cmd == ".index" || cmd == ".state" || cmd == ".group") && t.size() == 4) ||
               (cmd == ".meter" && t.size() == 3) || (cmd == ".reserve" && t.size() == 4)) {
      int count = cmd == ".reserve" ? indexOf(t[3], "", RegCount + 1) : 1;
      auto *bank = cmd == ".group" ? layout(t[3]) : nullptr;
      if (cmd == ".group") {
        if (!bank || !identifier(t[1]) || regId(t[1]) >= 0 || bufferId(t[1]) >= 0)
          return fail("Use .group name auto|rN fm6|fm2|pole|vca|midi");
        count = int(bank->fields.size());
      }
      if (count < 1)
        return fail("Invalid register count");
      int id = indexOf(t[2], "r", RegCount);
      auto freeRange = [&](int i) {
        return i >= 0 && i + count <= RegCount &&
               all_of(p.regs.begin() + i, p.regs.begin() + i + count,
                      [](auto &r) { return r.name.empty(); });
      };
      if (t[2] == "auto") {
        id = 0;
        while (id < RegCount && !freeRange(id))
          ++id;
      }
      if (!freeRange(id))
        return fail("Expected unused register range or auto");
      if (bank && !regs.emplace(t[1],id).second)
        return fail("Duplicate group name");
      if (bank && bank->name == "midi") {
        for (auto alias : {"_key", "_cc"})
          if (!regs.emplace(t[1] + alias, id + 1).second)
            return fail("Duplicate message field");
        for (auto alias : {"_velocity", "_value"})
          if (!regs.emplace(t[1] + alias, id + 2).second)
            return fail("Duplicate message field");
      }
      for (int n = 0; n < count; n++) {
        Register &r = p.regs[id + n];
        if (bank) {
          const auto &field = bank->fields[n];
          r.kind = field.index ? "index" : "state";
          r.name = t[1] + "_" + field.name;
          if (!regs.emplace(r.name,id+n).second)
            return fail("Duplicate group field");
          continue;
        }
        r.kind = cmd == ".reserve" ? "state" : cmd.substr(1);
        r.name = t[1] + (n ? "_" + to_string(n) : "");
        if (!regs.emplace(r.name, id + n).second)
          return fail("Duplicate name");
        if (r.kind == "param") {
          if (!number(t[3], r.low) || !number(t[4], r.high) || !number(t[5], r.initial))
            return fail("Bad parameter range");
          r.unit = t[6];
          if (t.size() == 9 && t[8] != "linear") {
            if (t[8] == "log")
              r.curve = -2;
            else if ((r.curve = indexOf(t[8], "b", Buffers)) < 0)
              return fail("Use linear, log or a table B0..B7");
          }
          r.cc = indexOf(t[7], "", 128);
          if (r.cc < 0 && t[7] != "-")
            return fail("CC must be 0..127 or -");
        } else if (cmd != ".reserve" && cmd != ".meter" && !number(t[3], r.initial))
          return fail("Invalid initial value");
      }
    } else
      return fail("Unknown directive or wrong argument count: " + cmd);
  }
  if (!loops.empty())
    return fail("Missing end for each");
  for (auto &[at, key] : inputNames) {
    line = at;
    if (find(p.ports[2].begin(), p.ports[2].end(), key) == p.ports[2].end())
      return fail("Expected MIDI input name or *");
  }
  if (!temps.empty()) {
    set<int> used;
    for (auto &[key, id] : regs)
      used.insert(id);
    for (auto &row : rows)
      for (auto &arg : row.tokens) {
        int base = regId(arg);
        // Keep implicit multi-register instructions clear too.
        if (base >= 0) {
          int width = row.tokens[0] == "filter" || row.tokens[0] == "biquad" ||
                              row.tokens[0] == "coeff" || row.tokens[0] == "adsr"
                          ? 5
                          : 1;
          for (int k = 0; k < width; k++)
            used.insert(base + k);
        }
      }
    int id = RegCount;
    for (auto &t : temps) {
      do {
        --id;
      } while (id >= 0 && (!p.regs[id].name.empty() || used.contains(id)));
      if (id < 0 || !regs.emplace(t, id).second)
        return fail("No scratch register available for shorthand");
      p.regs[id].kind = "index";
      p.regs[id].name = t;
    }
  }
  for (auto &row : rows) {
    line = row.line;
    auto &t = row.tokens;
    if (t[0] == "scale")
      t[0] = "mul";
    auto spec = find_if(begin(specs), end(specs), [&](auto &x) { return t[0] == x.name; });
    if (spec == end(specs))
      return fail("Unknown instruction " + t[0]);
    if (t.size() != strlen(spec->args) + 1)
      return fail("Wrong operand count for " + t[0]);
    Instruction i{Op(spec - specs), 0, 0, 0};
    uint8_t *dest[] = {&i.a, &i.b, &i.c};
    for (unsigned n = 0; n + 1 < t.size(); n++) {
      auto &a = t[n + 1];
      char k = spec->args[n];
      // Qualified fields and their flat disassembly spelling address the same word.
      if (isalpha((unsigned char)a[0]) || a[0] == '_')
        replace(a.begin(), a.end(), '.', '_');
      int v = regs.contains(a) ? regs[a] : regId(a);
      if (k == 'j') {
        int pc = p.entry(a);
        if (pc < 0)
          return fail("Unknown target " + a);
        i.b = uint8_t(pc);
        i.c = uint8_t(pc >> 8);
        continue;
      }
      if (k == 'u') {
        v = -1;
        for (int id = 0; id < 256; id++)
          if (auto *f = native(id); f && a == f->name) {
            v = id;
            break;
          }
      } else if (k == 'i')
        v = indexOf(a, "i", 8);
      else if (k == 'h' || k == 'o')
        v = ports.contains(a) ? int(find(p.ports[k == 'o'].begin(), p.ports[k == 'o'].end(), a) -
                                    p.ports[k == 'o'].begin())
                              : indexOf(a, "", Channels);
      else if (k == 'd' && v >= 0)
        v += Constants;
      else if (k == 'b' || k == 'w' || k == 'd')
        v = bufs.contains(a) ? bufs[a] : bufferId(a);
      else if ((k == 'v' || k == 'n') && v < 0) {
        double x;
        if (k == 'n' && ports.contains(a)) {
          if (i.op == Op::emit && find(p.ports[3].begin(), p.ports[3].end(), a) == p.ports[3].end())
            return fail("Expected a MIDI output port");
          x = ports.at(a);
        } else if (k == 'n' && a == "phase_max")
          x = numeric_limits<Phase>::max();
        else if (k == 'n' && musicalLiteral(a) >= 0)
          x = musicalLiteral(a);
        else if (!number(a, x) ||
                 (k == 'n' ? (x < 0 || x > UINT32_MAX || trunc(x) != x) : abs(x) > 1))
          return fail("Invalid literal " + a);
        Word val = k == 'n' ? Word(x) : toWord(encode(x));
        auto it = find(p.literals.begin(), p.literals.end(), val);
        v = Constants + int(it - p.literals.begin());
        if (v > 255)
          return fail("Too many literals");
        if (it == p.literals.end())
          p.literals.push_back(val);
      }
      if (v < 0 || v > 255)
        return fail("Invalid operand " + a);
      *dest[n] = uint8_t(v);
    }
    p.code.push_back(i);
    p.lines.push_back(line);
  }
  auto e = validate(p);
  return {std::move(p), std::move(e)};
}

string instruction(const Program &p, unsigned pc) {
  auto i = p.code[pc];
  auto spec = specs[int(i.op)];
  string s = spec.name;
  int args[] = {i.a, i.b, i.c};
  for (int n = 0; spec.args[n]; n++) {
    int v = args[n];
    char k = spec.args[n];
    s += n ? ", " : " ";
    if (k == 'j') {
      for (auto &l : p.labels)
        if (int(l.pc) == target(i)) {
          s += l.name;
          break;
        }
    } else if (k == 'o' || k == 'h')
      s += to_string(v);
    else if (k == 'i')
      s += "i" + to_string(v);
    else if (k == 'u')
      s += native(v)->name;
    else if (k == 'd' && v >= Constants)
      s += regName(v - Constants);
    else if (k == 'w' || k == 'b' || k == 'd')
      s += bufferName(v);
    else if (v >= Constants) {
      Word val = p.literals[v - Constants];
      s += k == 'n' ? to_string(val) : decimal(signalNumber(fromWord(val)));
    } else
      s += regName(v);
  }
  return s;
}
string disassemble(const Program &p) {
  ostringstream out;
  out << setprecision(17);
  bool named = false;
  for (int i = 0; i < 4; i++)
    for (auto &name : p.ports[i]) {
      out << (i & 1 ? ".out " : ".in ") << (i < 2 ? "audio " : "midi ") << name << "\n";
      named = true;
    }
  if (!named)
    out << ".io " << p.inputs << " " << p.outputs << "\n";
  if (p.capacity != 64)
    out << ".capacity " << p.capacity << "\n";
  for (int n = 0; n < RegCount; n++) {
    auto &r = p.regs[n];
    if (r.kind.empty())
      continue;
    out << "." << r.kind << " " << r.name << " r" << n;
    if (r.kind == "param")
      out << " " << r.low << " " << r.high << " " << r.initial << " " << r.unit << " "
          << (r.cc < 0 ? "-" : to_string(r.cc))
          << (r.curve == -2  ? " log"
              : r.curve >= 0 ? " b" + to_string(r.curve)
                             : "");
    else if (r.kind != "meter")
      out << " " << r.initial;
    out << "\n";
  }
  for (int n = 0; n < Buffers; n++) {
    auto &b = p.buffers[n];
    if (!b.size)
      continue;
    if (b.storage == Buffer::Stream) {
      out << ".stream " << b.name << " b" << n << "\n";
      continue;
    }
    out << (b.storage == Buffer::Shared ? ".shared "
            : b.table.empty()           ? ".buffer "
                                        : ".table ")
        << b.name << " b" << n;
    if (b.table.empty())
      out << " " << b.size;
    else
      for (auto v : b.table)
        out << " " << signalNumber(v);
    out << "\n";
  }
  for (unsigned pc = 0; pc < p.code.size(); pc++) {
    for (auto &l : p.labels)
      if (l.pc == pc)
        out << l.name << ":\n";
    out << "  " << instruction(p, pc) << "\n";
  }
  return out.str();
}

// DVM1 is field-encoded. Host structure padding and pointers never enter the file.
struct Writer {
  vector<uint8_t> data;
  void u(uint64_t n, int bytes = 4) {
    for (int i = 0; i < bytes; i++)
      data.push_back(uint8_t(n >> (8 * i)));
  }
  void str(const string &s) {
    u(s.size(), 1);
    data.insert(data.end(), s.begin(), s.end());
  }
  void real(double x) { u(bit_cast<uint64_t>(x), 8); }
};
struct Reader {
  const uint8_t *data;
  size_t left;
  bool bad = false;
  uint64_t u(int bytes = 4) {
    if (left < size_t(bytes)) {
      bad = true;
      return 0;
    }
    uint64_t v = 0;
    for (int i = 0; i < bytes; i++)
      v |= uint64_t(*data++) << (8 * i);
    left -= bytes;
    return v;
  }
  unsigned count(unsigned limit) {
    auto n = u();
    if (n > limit) {
      bad = true;
      return 0;
    }
    return unsigned(n);
  }
  string str() {
    auto n = u(1);
    if (n > 40 || left < n) {
      bad = true;
      return {};
    }
    string s((const char *)data, n);
    data += n;
    left -= n;
    return s;
  }
  double real() { return bit_cast<double>(u(8)); }
};
static uint32_t checksum(const uint8_t *data, size_t n) {
  uint32_t h = 2166136261u;
  while (n--)
    h = (h ^ *data++) * 16777619u;
  return h;
}
vector<uint8_t> save(const Program &p) {
  Writer w;
  bool extended = p.capacity != 64 ||
                  any_of(p.ports.begin(), p.ports.end(), [](auto &v) { return !v.empty(); });
  w.u(extended ? 0x324d5644 : 0x314d5644);
  w.u(profile, 1);
  w.u(DSP_PHASE_BITS, 1);
  w.u(p.inputs, 1);
  w.u(p.outputs, 1);
  if (extended) {
    w.u(p.capacity, 1);
    for (auto &v : p.ports) {
      w.u(v.size(), 1);
      for (auto &port : v)
        w.str(port);
    }
  }
  for (auto &r : p.regs) {
    w.str(r.curve == -1 ? r.kind : "mapped");
    if (r.kind.empty())
      continue;
    w.str(r.name);
    w.real(r.initial);
    if (r.kind == "param") {
      w.real(r.low);
      w.real(r.high);
      w.str(r.unit);
      w.u(r.cc + 1, 1);
      if (r.curve != -1)
        w.u(r.curve + 2, 1);
    }
  }
  for (auto &b : p.buffers) {
    w.str(b.name);
    w.u(b.size | (unsigned(b.storage) << 24));
    w.u(b.table.size());
    for (auto x : b.table)
      w.u(toWord(x), sizeof(Sample));
  }
  w.u(p.labels.size());
  for (auto &l : p.labels) {
    w.str(l.name);
    w.u(l.pc);
  }
  w.u(p.literals.size());
  for (auto x : p.literals)
    w.u(x, sizeof(Word));
  w.u(p.code.size());
  for (auto i : p.code) {
    w.u(int(i.op), 1);
    w.u(i.a, 1);
    w.u(i.b, 1);
    w.u(i.c, 1);
  }
  for (auto line : p.lines)
    w.u(line, 2);
  w.u(checksum(w.data.data(), w.data.size()));
  return std::move(w.data);
}
Result load(const uint8_t *data, size_t size) {
  if (!data || size < 12 || size > MaxFile)
    return {{}, "Invalid file size"};
  Reader end{data + size - 4, 4};
  if (checksum(data, size - 4) != end.u())
    return {{}, "Bad program checksum"};
  Reader r{data, size - 4};
  Program p;
  auto version = r.u();
  if ((version != 0x314d5644 && version != 0x324d5644) || r.u(1) != profile ||
      r.u(1) != DSP_PHASE_BITS)
    return {{}, "Wrong version, profile or phase width"};
  p.inputs = r.u(1);
  p.outputs = r.u(1);
  if (version == 0x324d5644) {
    p.capacity = r.u(1);
    for (auto &v : p.ports) {
      auto count = r.u(1);
      if (count > Channels)
        return {{}, "Invalid port count"};
      while (count--)
        v.push_back(r.str());
    }
  }
  for (auto &x : p.regs) {
    x.kind = r.str();
    if (x.kind.empty())
      continue;
    x.name = r.str();
    x.initial = r.real();
    if (x.kind == "param" || x.kind == "mapped") {
      x.low = r.real();
      x.high = r.real();
      x.unit = r.str();
      x.cc = int(r.u(1)) - 1;
      if (x.kind == "mapped") {
        x.kind = "param";
        x.curve = int(r.u(1)) - 2;
      }
    }
  }
  unsigned budget = MaxSamples;
  for (auto &b : p.buffers) {
    b.name = r.str();
    auto packed = r.u();
    if (packed >> 24 > 2 || (packed & 0xffffff) > budget)
      return {{}, "Invalid storage or size"};
    b.storage = Buffer::Storage(packed >> 24);
    b.size = packed & 0xffffff;
    budget -= b.size;
    b.table.resize(r.count(b.size));
    for (auto &x : b.table)
      x = fromWord(r.u(sizeof(Sample)));
  }
  p.labels.resize(r.count(MaxCode));
  for (auto &l : p.labels) {
    l.name = r.str();
    l.pc = r.count(MaxCode);
  }
  p.literals.resize(r.count(128));
  for (auto &x : p.literals)
    x = r.u(sizeof(Word));
  p.code.resize(r.count(MaxCode));
  for (auto &i : p.code)
    i = {Op(r.u(1)), uint8_t(r.u(1)), uint8_t(r.u(1)), uint8_t(r.u(1))};
  p.lines.resize(p.code.size());
  for (auto &l : p.lines)
    l = r.u(2);
  if (r.bad || r.left)
    return {{}, "Malformed program"};
  auto error = validate(p);
  return {std::move(p), std::move(error)};
}
} // namespace dsp
