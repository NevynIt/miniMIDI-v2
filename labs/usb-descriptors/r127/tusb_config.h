#pragma once
#ifdef R127_SIM
#define CFG_TUSB_MCU OPT_MCU_NONE
#define CFG_TUSB_OS OPT_OS_NONE
#define TUP_DCD_ENDPOINT_MAX 16
#define TUP_DCD_EDPT_ISO_ALLOC
#endif
#include "../r50/tusb_config.h"
#undef CFG_TUD_MSC
#undef CFG_TUH_ENABLED
#undef CFG_TUH_RPI_PIO_USB
#define CFG_TUD_MSC 0
#define CFG_TUH_ENABLED 0
#define CFG_TUH_RPI_PIO_USB 0
