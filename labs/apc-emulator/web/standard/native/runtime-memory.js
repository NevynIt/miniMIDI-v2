// Freestanding Clang can lower aggregate operations to these four routines.
// Arm compiler-rt supplies the corresponding __aeabi_* wrappers.
export const memorySource = `
using size_t = __SIZE_TYPE__;
using byte = unsigned char;
extern "C" void* memcpy(void* dst, const void* src, size_t n) {
  auto d = static_cast<byte*>(dst);
  auto s = static_cast<const byte*>(src);
  for (size_t i = 0; i < n; ++i) d[i] = s[i];
  return dst;
}
extern "C" void* memmove(void* dst, const void* src, size_t n) {
  if (reinterpret_cast<__UINTPTR_TYPE__>(dst) <= reinterpret_cast<__UINTPTR_TYPE__>(src)) return memcpy(dst, src, n);
  auto d = static_cast<byte*>(dst);
  auto s = static_cast<const byte*>(src);
  while (n) { --n; d[n] = s[n]; }
  return dst;
}
extern "C" void* memset(void* dst, int c, size_t n) {
  auto d = static_cast<byte*>(dst);
  for (size_t i = 0; i < n; ++i) d[i] = static_cast<byte>(c);
  return dst;
}
extern "C" int memcmp(const void* a, const void* b, size_t n) {
  auto x = static_cast<const byte*>(a);
  auto y = static_cast<const byte*>(b);
  for (size_t i = 0; i < n; ++i) if (x[i] != y[i]) return x[i] - y[i];
  return 0;
}
`;
