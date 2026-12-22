"""Extract the pinned R146 handshake, DMA setup and loss watchdog only."""
import sys
s=sys.stdin.read()
def part(start,end):
    a=s.index(start)
    return s[a:s.index(end,a)]
print(part('constexpr unsigned addr', 'uint8_t *memory;'))
print('static uint32_t *rings[4];')
print(part('unsigned txOffset','std::atomic<int16_t *>'))
print(part('void idlePin','bool reserve()'))
print(part('void stop(const','  // Park before'))
print('mode=local; why=reason; }')
print(part('bool resources()', '// Absolute channel assignments'))
print(part('void busPoll()', '__attribute__'))
