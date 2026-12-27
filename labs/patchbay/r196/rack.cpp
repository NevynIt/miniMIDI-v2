#include <stdint.h>
using Sample = int16_t;
// Adapted from Patchbay studio/mixer.hpp
constexpr unsigned gain(unsigned level) { return (level * 41943u + 512u) >> 10; }
static_assert(gain(100) == 4096 && gain(50) == 2048);
static_assert(7u * 32768u * 6610u + 2048u < 0x7fffffffu);

constexpr unsigned panGain(unsigned level, unsigned pan, unsigned side) {
    if (side == 1 && pan < 64)
        return (level * pan + 32) >> 6;
    if (side == 0 && pan > 64)
        // 4161 / 2^18 approximates 1/63, with full cut at 127.
        return (level * (127 - pan) * 4161u + 131072u) >> 18;
    return level;
}

inline int16_t pcm(int value) { return int16_t(value < -32768 ? -32768 : value > 32767 ? 32767 : value); }
struct Rack {
    // The delay lines are read only after one full trip. Resetting the write
    // count clears their history without a long memset on the audio thread.
    template <unsigned N> struct Delay {
        Sample data[N]{};
        unsigned cursor = 0, filled = 0;
        Sample read() const { return filled == N ? data[cursor] : 0; }
        void write(Sample v) {
            data[cursor] = v;
            if (++cursor == N)
                cursor = 0;
            if (filled < N)
                ++filled;
        }
        void reset() { cursor = filled = 0; }
    };
    template <unsigned N> struct Comb {
        Delay<N> line;
        int damping = 0;
        int tick(int x) {
            int y = line.read();
            damping = (3 * y + damping) / 4;
            line.write(pcm(x + damping * 3 / 4));
            return y;
        }
        void reset() {
            line.reset();
            damping = 0;
        }
    };
    template <unsigned N> struct Diffuser {
        Delay<N> line;
        int tick(int x) {
            int y = line.read() - x / 2;
            line.write(pcm(x + y / 2));
            return y;
        }
    };
    Comb<1301> a;
    Comb<1559> b;
    Comb<1747> c;
    Comb<1999> d;
    Diffuser<337> e;
    Diffuser<149> f;
    Delay<12000> echo;
    Delay<3000> grid;
    unsigned age, phase;
    int previous;
};
static Rack r;
// Each row: voice, trigger, level, pan, echo, space, depth, grid,
// bypass, attack, hold, decay, feedback, output L, output R.
static Sample rows[32][15];
extern "C" {
Sample *buffer() { return rows[0]; }
unsigned bytes() { return sizeof(r)+sizeof(rows); }
void clearRack() {
    r.a.reset(); r.b.reset(); r.c.reset(); r.d.reset();
    r.e.line.reset(); r.f.line.reset(); r.echo.reset(); r.grid.reset();
    r.age=48000; r.phase=0; r.previous=0;
}
void process() {
    for(auto &p: rows) {
        if(p[1]) r.age=0;
        unsigned attack=48+p[9]*2400/127, hold=48+p[10]*9600/127, decay=480+p[11]*24000/127;
        unsigned t=r.age;
        if(t<48000) ++r.age;
        // Web Tracks trigger envelope scaled to integer frames.
        int depth=p[6]*4096/127;
        int duck=t<attack ? depth*t/attack : t<attack+hold ? depth :
            t<attack+hold+decay ? depth*(attack+hold+decay-t)/decay : 0;
        int x=p[0], mode=p[8]?0:p[7];
        if(mode!=r.previous) { r.phase=0; r.previous=mode; }
        if(mode==2 && r.grid.filled==3000) x=r.grid.read();
        r.grid.write(x);
        if(mode==1 && r.phase>=1500) x=0;
        if(++r.phase==3000) r.phase=0;
        int v=pcm(x*int(gain(p[2]))/4096);
        if(!p[8]) v=v*(4096-duck)/4096;
        int delayed=r.echo.read();
        r.echo.write(pcm((p[8]?0:v*p[4]/127)+delayed*p[12]/128));
        int send=p[8]?0:v*p[5]/127;
        int sum=r.a.tick(send)+r.b.tick(send)+r.c.tick(send)+r.d.tick(send);
        int room=r.f.tick(r.e.tick(sum/4));
        int wet=p[8]?0:(room+delayed)/2;
        for(int side=0;side<2;++side)
            p[13+side]=pcm(v*int(panGain(4096,p[3],side))/4096+wet);
    }
}
}
