#pragma once
#include "banks.hpp"
namespace crossing {
bool mount(mm161::Source src,mm160::Store pages);
unsigned commit(mm161::Sink sink);
}
extern "C" {
unsigned char *buffer(unsigned n);
int install(int gm);
int loadProject();
unsigned storeProject();
unsigned char *projectData();
int cmd(int op,int a=0,int b=0,int c=0);
const char *message();
void mute(int value);
short *render();
int drain(int *dst,int count);
void view(int *state,unsigned char *lamps,int which);
}
