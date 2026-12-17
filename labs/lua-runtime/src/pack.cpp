// Field traversal adapted from Jill's lua_pack/pack.cpp. All temporaries and
// schemas are owned by the invoking Lua state, including on an error/longjmp.
#include "pack.hpp"
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <lua.hpp>
#include <new>
namespace mm {
namespace {
constexpr int limit = 32768, maxItems = 8192, maxNodes = 96, maxDepth = 8;
constexpr char meta[] = "mm.format";
struct Name {
  int at, len;
};
struct Field {
  Name key, ref;
  int end, repeat, array, bits, bitpos;
  char type;
  bool integer() const { return std::strchr("bBhHiIlLqQnNX", type); }
};
struct Format {
  const char *s;
  Field *fields;
  int count;
  bool big;
};
struct Parser {
  lua_State *L;
  Format &fmt;
  const char *s;
  int pos = 0;
  char peek() {
    while (s[pos] && std::strchr(" \t\r\n,", s[pos]))
      pos++;
    return s[pos];
  }
  void require(char c) {
    if (peek() != c) luaL_error(L, "expected '%c' at byte %d", c, pos + 1);
    pos++;
  }
  bool digit() { return s[pos] >= '0' && s[pos] <= '9'; }
  int number() {
    peek();
    if (!digit()) luaL_error(L, "expected number at byte %d", pos + 1);
    int v = 0;
    while (digit()) {
      v = v * 10 + s[pos++] - '0';
      if (v > maxItems) luaL_error(L, "count exceeds limit");
    }
    return v;
  }
  Name name() {
    require('\'');
    int start = pos;
    while (s[pos] && s[pos] != '\'')
      pos++;
    int n = pos - start;
    if (!n || n > 63 || !s[pos] || (n == 6 && !std::memcmp(s + start, "__size", 6)))
      luaL_error(L, "invalid field name");
    pos++;
    return {start, n};
  }
  bool equal(Name a, Name b) { return a.len == b.len && !std::memcmp(s + a.at, s + b.at, a.len); }
  void group(int depth) {
    if (depth > maxDepth) luaL_error(L, "format nesting exceeds limit");
    int first = fmt.count;
    while (peek() && peek() != '}') {
      if (fmt.count == maxNodes) luaL_error(L, "too many fields");
      int idx = fmt.count++;
      Field &f = fmt.fields[idx];
      f = {};
      f.array = -1;
      f.repeat = 1;
      if (peek() == '\'')
        f.key = name();
      else if (digit())
        f.repeat = number();
      if (f.repeat == 0) luaL_error(L, "zero repetition");
      f.type = peek();
      if (!f.type) luaL_error(L, "missing field type");
      pos++;
      if (f.type == '{') {
        group(depth + 1);
        require('}');
      } else if (f.type == '<') {
        f.bitpos = pos;
        for (;;) {
          int n = number();
          if (!n || n > 64 - f.bits) luaL_error(L, "bitfield must fit 1..64 bits");
          f.bits += n;
          if (peek() == '>') break;
          require(':');
        }
        require('>');
      } else if (!std::strchr("xXcbB?hHiIlLqQnNfdsp", f.type))
        luaL_error(L, "unsupported type '%c' at byte %d", f.type, pos);
      if (peek() == '[') {
        pos++;
        if (peek() == '\'')
          f.ref = name();
        else
          f.array = number();
        require(']');
      }
      bool found = !f.ref.len;
      for (int k = first; k < idx; k = fmt.fields[k].end) {
        auto &prev = fmt.fields[k];
        if (f.key.len && equal(prev.key, f.key)) luaL_error(L, "duplicate field");
        if (f.ref.len && equal(prev.key, f.ref) && prev.integer() && prev.array < 0 && !prev.ref.len)
          found = true;
      }
      if (!found) luaL_error(L, "length must refer to an earlier scalar integer");
      if (f.type == 'x' && f.key.len) luaL_error(L, "padding cannot be named");
      f.end = fmt.count;
    }
    if (fmt.count == first) luaL_error(L, "empty format or group");
  }
};
constexpr uint64_t mask(int n) {
  return n == 64 ? UINT64_MAX : (uint64_t(1) << n) - 1;
}
uint64_t integer(lua_State *L, int at, int bits, bool sign) {
  if (!sign && lua_type(L, at) == LUA_TSTRING) {
    size_t n;
    auto s = lua_tolstring(L, at, &n);
    uint64_t x = 0;
    if (!n || n > 20) luaL_error(L, "bad unsigned number");
    for (size_t i = 0; i < n; ++i) {
      unsigned d = s[i] - '0';
      if (d > 9 || x > (UINT64_MAX - d) / 10) luaL_error(L, "bad unsigned number");
      x = x * 10 + d;
    }
    if (x > mask(bits)) luaL_error(L, "integer out of range");
    return x;
  }
  int64_t v = luaL_checkinteger(L, at);
  if (sign && bits < 64) {
    int64_t m = int64_t(1) << (bits - 1);
    if (v < -m || v >= m) luaL_error(L, "signed integer out of range");
  } else if (!sign && (v < 0 || uint64_t(v) > mask(bits)))
    luaL_error(L, "unsigned integer out of range");
  return uint64_t(v) & mask(bits);
}
void unsignedValue(lua_State *L, uint64_t v) {
  if (v <= uint64_t(LUA_MAXINTEGER))
    lua_pushinteger(L, lua_Integer(v));
  else {
    char buf[21];
    std::snprintf(buf, sizeof buf, "%llu", (unsigned long long)v);
    lua_pushstring(L, buf);
  }
}
struct Cursor {
  lua_State *L;
  Format &fmt;
  const char *in;
  char *out;
  size_t end, pos = 0;
  int work = 0;
  void check(size_t n) {
    if (n > end - pos) luaL_error(L, "buffer boundary at byte %d", int(pos + 1));
  }
  void put(const char *s, size_t n) {
    check(n);
    if (out && n) std::memcpy(out + pos, s, n);
    pos += n;
  }
  uint64_t word(int n, uint64_t v = 0) {
    check(n);
    uint64_t x = 0;
    for (int i = 0; i < n; i++) {
      int shift = 8 * (fmt.big ? n - i - 1 : i);
      if (in)
        x |= uint64_t(uint8_t(in[pos])) << shift;
      else if (out)
        out[pos] = char(v >> shift);
      pos++;
    }
    return x;
  }
  void bits(const Field &f, int at) {
    auto n = (f.bits + 7) / 8;
    uint64_t v = 0;
    if (in) {
      v = word(n);
      lua_newtable(L);
    } else
      luaL_checktype(L, at, LUA_TTABLE);
    Parser parser{L, fmt, fmt.s, f.bitpos};
    int shift = 0, i = 0;
    while (shift < f.bits) {
      int w = parser.number();
      ++i;
      if (in) {
        unsignedValue(L, (v >> shift) & mask(w));
        lua_rawseti(L, -2, i);
      } else {
        lua_rawgeti(L, at, i);
        v |= integer(L, -1, w, false) << shift;
        lua_pop(L, 1);
      }
      shift += w;
      if (shift < f.bits) parser.require(':');
    }
    if (!in) {
      if (int(lua_rawlen(L, at)) != i) luaL_error(L, "bad bitfield length");
      word(n, v);
    }
  }
  void scalar(const Field &f, int at) {
    char c = f.type;
    if (c == '<') {
      bits(f, at);
      return;
    }
    if (c == 's' || c == 'p' || c == 'c') {
      if (in) {
        size_t n = 1;
        if (c == 's') {
          auto stop = (const char *)std::memchr(in + pos, 0, end - pos);
          if (!stop) luaL_error(L, "unterminated string");
          n = size_t(stop - (in + pos));
        } else if (c == 'p')
          n = word(1);
        check(n);
        lua_pushlstring(L, in + pos, n);
        pos += n + (c == 's');
        return;
      }
      size_t n;
      luaL_checktype(L, at, LUA_TSTRING);
      const char *s = lua_tolstring(L, at, &n);
      if ((c == 'c' && n != 1) || (c == 'p' && n > 255) || (c == 's' && std::memchr(s, 0, n)))
        luaL_error(L, "invalid string length or NUL");
      if (c == 'p') word(1, n);
      put(s, n);
      if (c == 's') word(1);
      return;
    }
    if (c == '?') {
      if (in)
        lua_pushboolean(L, word(1) != 0);
      else {
        luaL_checktype(L, at, LUA_TBOOLEAN);
        word(1, lua_toboolean(L, at));
      }
      return;
    }
    if (c == 'f' || c == 'd') {
      if (in) {
        if (c == 'f')
          lua_pushnumber(L, std::bit_cast<float>(uint32_t(word(4))));
        else
          lua_pushnumber(L, std::bit_cast<double>(word(8)));
      } else {
        double d = luaL_checknumber(L, at);
        if (c == 'f')
          word(4, std::bit_cast<uint32_t>(float(d)));
        else
          word(8, std::bit_cast<uint64_t>(d));
      }
      return;
    }
    int n = std::strchr("bBX", c) ? 1 : std::strchr("hH", c) ? 2 : std::strchr("qQ", c) ? 8 : 4;
    bool sign = std::strchr("bhilqn", c) != nullptr;
    if (!in) {
      word(n, integer(L, at, n * 8, sign));
      return;
    }
    auto v = word(n);
    if (!sign)
      unsignedValue(L, v);
    else {
      if (v & (uint64_t(1) << (8 * n - 1))) v |= ~mask(8 * n);
      lua_pushinteger(L, std::bit_cast<int64_t>(v));
    }
  }
  void key(Name name) { lua_pushlstring(L, fmt.s + name.at, name.len); }
  void group(int start, int stop, int at) {
    if (in) {
      lua_newtable(L);
      at = lua_gettop(L);
    } else
      luaL_checktype(L, at, LUA_TTABLE);
    size_t base = pos;
    int ordinal = 0;
    for (int k = start; k < stop; k = fmt.fields[k].end) {
      const Field &f = fmt.fields[k];
      int len = f.array;
      if (f.ref.len) {
        key(f.ref);
        lua_rawget(L, at);
        auto count = luaL_checkinteger(L, -1);
        lua_pop(L, 1);
        if (count < 0 || count > maxItems) luaL_error(L, "invalid field length");
        len = int(count);
      }
      for (int j = 0; j < f.repeat; j++) {
        int n = len < 0 ? 1 : len;
        if ((work += n + 1) > 2 * maxItems + 1) luaL_error(L, "too many values");
        if (f.type == 'x') {
          for (int z = 0; z < n; z++)
            word(1);
          continue;
        }
        ++ordinal;
        if (!in) {
          if (f.key.len) {
            key(f.key);
            lua_rawget(L, at);
          } else
            lua_rawgeti(L, at, ordinal);
        }
        if (len >= 0) {
          if (in)
            lua_createtable(L, n, 0);
          else {
            luaL_checktype(L, -1, LUA_TTABLE);
            if (int(lua_rawlen(L, -1)) != n) luaL_error(L, "array length mismatch at item %d", ordinal);
          }
        }
        int container = lua_gettop(L);
        for (int i = 1; i <= n; i++) {
          if (!in && len >= 0) lua_rawgeti(L, container, i);
          if (f.type == '{')
            group(k + 1, f.end, lua_gettop(L));
          else
            scalar(f, lua_gettop(L));
          if (len >= 0) {
            if (in)
              lua_rawseti(L, container, i);
            else
              lua_pop(L, 1);
          }
        }
        if (in) {
          if (f.key.len) {
            key(f.key);
            lua_pushvalue(L, -2);
            lua_rawset(L, at);
          }
          lua_rawseti(L, at, ordinal);
        } else
          lua_pop(L, 1);
      }
    }
    if (in) {
      lua_pushinteger(L, pos - base);
      lua_setfield(L, at, "__size");
    }
  }
};
Format &schema(lua_State *L) {
  luaL_checkstack(L, 64, "packing");
  return *static_cast<Format *>(luaL_checkudata(L, 1, meta));
}
size_t offset(lua_State *L, int at, size_t n) {
  auto p = luaL_optinteger(L, at, 1);
  if (p < 1 || uint64_t(p - 1) > n) luaL_error(L, "invalid offset");
  return size_t(p - 1);
}
int pack(lua_State *L) {
  auto &f = schema(L);
  size_t len = 0;
  const char *base = nullptr;
  if (!lua_isnoneornil(L, 3)) base = luaL_checklstring(L, 3, &len);
  if (len > limit) luaL_error(L, "buffer too large");
  auto start = offset(L, 4, len);
  Cursor c{L, f, nullptr, nullptr, base ? len : limit, start};
  c.group(0, f.count, 2);
  if (!base) len = c.pos;
  c.out = (char *)lua_newuserdatauv(L, len, 0);
  if (base && len) std::memcpy(c.out, base, len);
  c.pos = start;
  c.work = 0;
  c.end = len;
  c.group(0, f.count, 2);
  lua_pushlstring(L, c.out, len);
  lua_pushinteger(L, c.pos + 1);
  return 2;
}
int unpack(lua_State *L) {
  auto &f = schema(L);
  size_t n;
  auto b = luaL_checklstring(L, 2, &n);
  if (n > limit) luaL_error(L, "buffer too large");
  Cursor c{L, f, b, nullptr, n, offset(L, 3, n)};
  c.group(0, f.count, 0);
  lua_pushinteger(L, c.pos + 1);
  return 2;
}
int sizeOf(lua_State *L) {
  auto &f = schema(L);
  Cursor c{L, f, nullptr, nullptr, limit};
  c.group(0, f.count, 2);
  lua_pushinteger(L, c.pos);
  return 1;
}
int describe(lua_State *L) {
  lua_pushstring(L, schema(L).s);
  return 1;
}
int print(lua_State *L) {
  lua_getglobal(L, "print");
  describe(L);
  lua_call(L, 1, 0);
  return 0;
}
} // namespace
int compile(lua_State *L) {
  size_t len;
  const char *s = luaL_checklstring(L, 1, &len);
  if (!len || len > 1024 || std::memchr(s, 0, len)) return luaL_error(L, "invalid format size");
  auto f = new (lua_newuserdatauv(L, sizeof(Format), 2)) Format{s, nullptr, 0, false};
  luaL_setmetatable(L, meta);
  lua_pushvalue(L, 1);
  lua_setiuservalue(L, -2, 1);
  size_t count = len < maxNodes ? len : maxNodes;
  f->fields = (Field *)lua_newuserdatauv(L, sizeof(Field) * count, 0);
  lua_setiuservalue(L, -2, 2);
  Parser p{L, *f, s};
  if (!std::strncmp(s, "be:", 3) || !std::strncmp(s, "le:", 3)) {
    f->big = *s == 'b';
    p.pos = 3;
  }
  p.group(0);
  if (p.peek()) return luaL_error(L, "unexpected closing brace");
  return 1;
}
int hex(lua_State *L) {
  size_t n;
  auto s = luaL_checklstring(L, 1, &n);
  if (n > limit) return luaL_error(L, "buffer too large");
  auto p = (char *)lua_newuserdatauv(L, n * 2, 0);
  constexpr char digits[] = "0123456789abcdef";
  for (size_t i = 0; i < n; ++i) {
    auto c = uint8_t(s[i]);
    p[2 * i] = digits[c >> 4];
    p[2 * i + 1] = digits[c & 15];
  }
  lua_pushlstring(L, p, n * 2);
  return 1;
}
int unhex(lua_State *L) {
  size_t n;
  auto s = luaL_checklstring(L, 1, &n);
  if (n > limit * 3) return luaL_error(L, "hex too long");
  auto p = (char *)lua_newuserdatauv(L, n / 2, 0);
  int a = -1, k = 0;
  for (size_t i = 0; i < n; i++) {
    unsigned char c = s[i];
    if (c && std::strchr(" \t\n\r", c)) continue;
    int d = c >= '0' && c <= '9'                 ? c - '0'
            : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10
                                                 : -1;
    if (d < 0) return luaL_error(L, "bad hex at byte %d", int(i + 1));
    if (a < 0)
      a = d;
    else {
      if (k >= limit) return luaL_error(L, "buffer too large");
      p[k++] = char(16 * a + d);
      a = -1;
    }
  }
  if (a >= 0) return luaL_error(L, "odd number of hex digits");
  lua_pushlstring(L, p, k);
  return 1;
}
void installPack(lua_State *L) {
  static const luaL_Reg methods[] = {{"pack", pack},   {"unpack", unpack},       {"size", sizeOf},
                                     {"print", print}, {"__tostring", describe}, {nullptr, nullptr}};
  luaL_newmetatable(L, meta);
  luaL_setfuncs(L, methods, 0);
  lua_pushvalue(L, -1);
  lua_setfield(L, -2, "__index");
  lua_pushboolean(L, 0);
  lua_setfield(L, -2, "__metatable");
  lua_pop(L, 1);
}
} // namespace mm
