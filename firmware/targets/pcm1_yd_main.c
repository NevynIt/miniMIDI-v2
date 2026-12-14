#include "pcm1.h"
#include "pcm1_instance.h"

int main(void) {
    static mm_pcm1 owner;
    if (!mm_pcm1_init(&owner)) {
        for (;;) {} /* fail closed */
    }
    for (;;) mm_pcm1_service(&owner);
}
