#pragma once
#include "../../probe-hub/experiments/tusb_config.h"
// One physical USB controller, mutually exclusive roles selected by strap + UID.
#define CFG_TUD_ENABLED 1
#define CFG_TUD_MAX_SPEED OPT_MODE_FULL_SPEED
#define CFG_TUD_CDC 1
#define CFG_TUD_CDC_RX_BUFSIZE 64
#define CFG_TUD_CDC_TX_BUFSIZE 12288
