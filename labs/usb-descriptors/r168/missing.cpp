// Rebuild the directory and checksums, leaving a valid but incomplete project.
#include "player.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
static uint8_t original[600000], dst[600000];
int main() {
    using namespace mm161;
    auto f = fopen("build/After.mmp", "rb");
    assert(f);
    Project project;
    assert(project.open(original, fread(original, 1, sizeof original, f)) == Status::ok);
    fclose(f);
    Builder copy(dst, sizeof dst, 4);
    for (unsigned i = 0; i < project.count(); ++i) {
        auto name = project.at(i)->name;
        if (strcmp(name, "Dusk.wav"))
            assert(copy.copy(project, name));
    }
    auto n = copy.finish();
    f = fopen("build/Missing.mmp", "wb");
    assert(f && n && fwrite(dst, 1, n, f) == n && !fclose(f));
}
