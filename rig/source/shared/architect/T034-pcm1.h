#ifndef MM_PCM1_H
#define MM_PCM1_H
/* Standalone diagnostic only. Instantiated once on native FS port 0. */
#include <stdbool.h>
#include <stdint.h>
enum { P1_FREQ=48000, P1_CHANNELS=1, P1_SAMPLES=48, P1_PACKET=96,
       P1_BURST=64, P1_AS_IF=1, P1_EP_IN=0x81, P1_SNAP_BYTES=256 };
typedef enum { P1_NEVER=0, P1_PENDING=1, P1_COMPLETED=2, P1_CANCELLED=3,
               P1_RETIRE_BLOCKED=4, P1_QUIESCENT=5 } p1_stop_result;
typedef struct mm_pcm1 mm_pcm1;
/* Complete mm_pcm1 in Device-owned pcm1_instance.h; one static instance.
   Init starts safe at alt 0 with USB diagnostics available. No allocation/blocking
   in steady state; USB service + snapshot serialization owned only by Device. */
bool mm_pcm1_init(mm_pcm1 *);
void mm_pcm1_service(mm_pcm1 *);
#endif
