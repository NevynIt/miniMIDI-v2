#include "deck.hpp"
extern "C" {
unsigned char softVoice_bytes[sizeof(starter::Voice)];
unsigned char sampleVoice_bytes[sizeof(samples::Voice)];
unsigned char keys_bytes[sizeof(r76::Keys)];
unsigned char sample_bytes[sizeof(samples::Instrument)];
unsigned char fx_bytes[sizeof(studio::Fx) * 2];
unsigned char deck_bytes[sizeof(r76::Deck)];
unsigned char pcm_bytes[sizeof(samples::Cache::pcm)];
unsigned char cache_bytes[sizeof(samples::Cache)];
unsigned char held_bytes[sizeof(r76::Deck::held)];
}
