// Requested C++ heap payload. Allocator headers, C allocations and stack are separate.
#include <cstddef>
#include <cstdlib>
#include <new>
#include <algorithm>
namespace footprint {
size_t used = 0, peak = 0, calls = 0, releases = 0;
struct alignas(std::max_align_t) Block {
  size_t n;
};
} // namespace footprint
void *operator new(size_t size) {
  using namespace footprint;
  auto *p = static_cast<Block *>(std::malloc(sizeof(Block) + size));
  if (!p)
    std::abort();
  p->n = size;
  ++calls;
  used += size;
  peak = std::max(peak, used);
  return p + 1;
}
void *operator new[](size_t n) { return ::operator new(n); }
void operator delete(void *data) noexcept {
  if (!data)
    return;
  using namespace footprint;
  auto *p = static_cast<Block *>(data) - 1;
  ++releases;
  used -= p->n;
  std::free(p);
}
void operator delete[](void *p) noexcept { ::operator delete(p); }
void operator delete(void *p, size_t) noexcept { ::operator delete(p); }
void operator delete[](void *p, size_t) noexcept { ::operator delete(p); }
