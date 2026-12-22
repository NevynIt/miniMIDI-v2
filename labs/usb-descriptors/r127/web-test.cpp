#include <cassert>
#include <cstdio>
#include <cstdint>
extern "C" const char* r127Run(int, int, int);
extern "C" const int16_t* r127Play(int, int);
int main() {
    for (int m = 0; m < 5; ++m) {
        for (int c = 0; c < 2; ++c) {
            auto* s = r127Play(m, c);
            assert(s);
            uint32_t hash = 2166136261u;
            bool any = false;
            for (int i = 0; i < 192000; ++i) {
                if ((m == 2 && (i & 1)) || (m == 3 && !(i & 1)))
                    assert(!s[i]);
                if (m == 4 && (i & 1))
                    assert(s[i] == s[i - 1]);
                if (s[i])
                    any = true;
                hash = (hash ^ uint16_t(s[i])) * 16777619u;
            }
            assert(any);
            printf("%u\n", hash);
        }
    }
    for (int f = 0; f <= 1; ++f) {
        auto result = r127Run(0, 300, f);
        for (int k = 1; k < 40; ++k)
            result = r127Run(-1, 300, f);
        puts(result);
    }
}
