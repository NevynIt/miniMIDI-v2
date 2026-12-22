#include "session.hpp"
#include <emscripten/emscripten.h>
static Session session;
static int16_t block[384];
static unsigned char lamps[175];
extern "C" {
EMSCRIPTEN_KEEPALIVE void sendEvent(unsigned x){session.event(x);}
EMSCRIPTEN_KEEPALIVE unsigned render(){auto state=session.render(block,lamps); session.info(lamps+165);return state;}
EMSCRIPTEN_KEEPALIVE void *pcm(){return block;}
EMSCRIPTEN_KEEPALIVE void *lights(){return lamps;}
EMSCRIPTEN_KEEPALIVE void *bank(){return session.samples;}
EMSCRIPTEN_KEEPALIVE void loaded(unsigned n){session.quiet(); session.length=n<=Session::limit?n:0;}
}
