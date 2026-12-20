#pragma once
#include "engine.hpp"
extern "C" {
int reset_take(unsigned score, int glide);
int patch_take(unsigned fs, unsigned fd, unsigned fw, unsigned ss, unsigned sd, unsigned sw,
               unsigned ts, unsigned td, unsigned tw, unsigned key, unsigned trig);
const undertow::Row *pull_take(unsigned n);
int clipped();
}
