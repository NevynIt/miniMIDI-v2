// Link the same schedule and recorder on M33. No target access.
#include "schedule.hpp"
using namespace test38;
Schedule plan38;
volatile uint8_t sample38[Capture];
int main() {
    for (auto &v : sample38)
        v = 0;
    return !plan38.prepare(0);
}
