#pragma once

// CDC 0 is always the control session. Target slots are numbered from 1.
#ifdef HUB_FOUR
#define HUB_PORTS 4
#else
#define HUB_PORTS 3
#endif
