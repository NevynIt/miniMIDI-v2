// Connect the actual line parser and command handler to a POSIX test terminal.
#include "core.hpp"
#include <cstdio>

struct Fixture : hub::Device {
    void release() override {}
    bool reset(unsigned slot, bool) override { return slot != 3; }
    bool uart(unsigned slot, bool on) override {
        ports[slot - 1].enabled = on;
        return true;
    }
    bool pending() const override { return false; }
    void resources(char *, size_t) const override {}
    unsigned now() const override { return 0; }
};

int main() {
    Fixture fixture;
    fixture.serial = "1111222233334444";
    hub::Hub state(fixture);
    hub::Line line;
    char text[448];
    for (int c; (c = getchar()) != EOF;) {
        if (!line.feed(char(c)))
            continue;
        if (line.invalid || !line.n)
            puts("ERR LINE");
        else {
            state.command(line.text, text, sizeof text);
            puts(text);
        }
        fflush(stdout);
        line.clear();
    }
}
