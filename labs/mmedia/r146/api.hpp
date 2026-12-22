#pragma once
#include <cstdint>
namespace pi {
void measureAudio();
bool parkAudio(bool);
void paint(uint32_t *);
void poll();
void panic();
void close();
bool command(const char *);
bool packet(const uint8_t *);
bool running();
void mix(void *);
bool sector(unsigned, void *);
void betweenSectors();
unsigned blocks();
void eject();
unsigned available();
bool busCommand(const char *);
void busPoll();
void busStop();
bool busActive();
void route(void *);
} // namespace pi
namespace pi {
bool panelCommand(const char *);
void panelPoll();
bool nativePanel(const uint8_t *);
void disconnectPanel();
void key(unsigned index, const uint8_t *);
void stopMusic();
bool startHost();
bool occupied();
bool hostActive();
bool hostLamp(const uint8_t *);
bool hostCommand(const char *);
void hostPoll();
void incoming(const uint8_t *, bool);
void resetPanel(bool);
bool sampler();
} // namespace pi
namespace pi {
unsigned sampleVolume();
bool muted();
} // namespace pi
