#include "pcm1_instance.h"

static mm_pcm1 device; /* includes the private RAM-only PDW1 receipt */

int main(void)
{
    if (!mm_pcm1_init(&device)) return 1;
    for (;;) mm_pcm1_service(&device);
}
