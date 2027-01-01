#pragma once
#define CFG_TUH_ENABLED 1
#define CFG_TUH_MAX_SPEED OPT_MODE_FULL_SPEED
#ifdef APC_STANDALONE
#ifdef MPK_PC
// TinyUSB's single-byte hub status mask covers ports 1 through 7.
#define CFG_TUH_DEVICE_MAX 7
#else
#define CFG_TUH_DEVICE_MAX 4
#endif
#define CFG_TUH_API_EDPT_XFER 1
#else
#define CFG_TUH_DEVICE_MAX 2
#endif
#define CFG_TUH_HUB 1
#ifdef MPK_PC
#define CFG_TUH_MIDI 7
#define CFG_TUH_MIDI_STREAM_API 0
#define CFG_TUH_MIDI_RX_BUFSIZE 128
#define CFG_TUH_MIDI_TX_BUFSIZE 128
#else
#define CFG_TUH_MIDI 2
#define CFG_TUH_MIDI_RX_BUFSIZE 256
#define CFG_TUH_MIDI_TX_BUFSIZE 256
#endif
#define CFG_TUH_ENUMERATION_BUFSIZE 1024
#define CFG_TUH_TASK_QUEUE_SZ 64
#ifdef MPK_PC
#define CFG_TUD_ENABLED 1
#ifdef WS_PIO_HOST
#define CFG_TUH_RPI_PIO_USB 1
#else
#define CFG_TUD_RPI_PIO_USB 1
#endif
#define CFG_TUD_MAX_SPEED OPT_MODE_FULL_SPEED
#define CFG_TUD_ENDPOINT0_SIZE 64
#define CFG_TUD_CDC 1
#define CFG_TUD_CDC_RX_BUFSIZE 512
#define CFG_TUD_CDC_TX_BUFSIZE 2048
#define CFG_TUD_CDC_EP_BUFSIZE 64
#endif
