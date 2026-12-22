#pragma once
#define CFG_TUSB_MCU OPT_MCU_NONE
#define CFG_TUSB_OS OPT_OS_NONE
#define TUP_DCD_ENDPOINT_MAX 16
#include "../../r50/tusb_config.h"
#undef CFG_TUD_ENABLED
#define CFG_TUD_ENABLED 0
#undef CFG_TUH_RPI_PIO_USB
#define CFG_TUH_RPI_PIO_USB 0
