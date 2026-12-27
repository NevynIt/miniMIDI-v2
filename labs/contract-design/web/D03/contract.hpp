#pragma once
#include "../../D02/final/contract.hpp"

namespace minimidi {
namespace processing {
using Sample = std::int16_t;
using Count = std::uint16_t;
enum class Result : std::uint32_t { ok=0, idle=1, invalid=2, stopped=3, fault=4 };

// Owner recovery for each exclusive failed PB destination, before any
// reader, transfer or clock advance. Does not discharge note obligations.
inline void discard(Pcm& output) noexcept { output=Pcm{}; }
inline void discard(MidiWindow& output) noexcept { output.clear(); }

// Offline dimensions per job. One MIDI port here means one D02 window,
// potentially carrying many local route IDs. Count every selected job.
struct Work {
    static constexpr unsigned frames=32;
    Count voices, audioIn, audioOut, midiIn, midiOut;
    bool hasRR; // exactly one bounded step per granted turn when true
    unsigned rate=48000; // selected build profile, frames per second
    constexpr unsigned maxEvents() const { return midiIn * MidiWindow::capacity; }
};

// Provider contract for typed and native calls. Serialize PB, RR and lifecycle.
// Setup is value-initializable and copy-assignable. Keep it small. Processor
// is value-initializable and assignable from a fresh value. prepare checks
// static valid(config), copies Setup and resets state while stopped. Pin
// referenced assets through stop. Never touch retired assets from old state.
// Supply constexpr Work work, process(setup,block,ports) and, if hasRR,
// step(setup). No throws. PB returns ok (including silence), invalid before
// any mutation, or fault after a possible partial update. RR may also return
// idle for no progress. Job returns stopped when inactive.
template<class Processor>
class Job {
public:
    using Setup = typename Processor::Setup;
    using Ports = typename Processor::Ports;
    static constexpr Work work = Processor::work;
    Job() = default;
    Job(const Job&) = delete;
    Job& operator=(const Job&) = delete;

    [[nodiscard]] Result prepare(const Setup& config) noexcept {
        if (active || !Processor::valid(config)) return Result::invalid;
        setup=config;
        state=Processor{};
        active=true;
        return Result::ok;
    }
    // Owner supplies one coherent block in order. Ports expire on return.
    // No rollback: on any non-ok PB result discard each exclusively owned
    // output before further use, including delayed taps, or suppress every
    // use through retirement. Never replay a faulted block. Clean up note
    // ownership and prepare afresh. Use separate storage if originals must
    // survive. In-place requires the last use of the original input.
    [[nodiscard]] Result pb(Block block, const Ports& ports) noexcept {
        if (!active) return Result::stopped;
        if (block>last_block) return Result::invalid;
        const auto result=state.process(setup,block,ports);
        if (result==Result::fault) active=false;
        return result;
    }
    [[nodiscard]] Result rr() noexcept {
        if (!active) return Result::stopped;
        if constexpr (work.hasRR) {
            const auto result=state.step(setup);
            if (result==Result::fault) active=false;
            return result;
        }
        return Result::idle;
    }
    // Quiesce first. Clears Setup, retains state storage until reset.
    // Resources may retire after stop. No reset/destructor may access them.
    void stop() noexcept { active=false; setup={}; }
private:
    Setup setup{};
    Processor state{};
    bool active=false;
};

// Native v1. The loader supplies an aligned live Job and matching schemas.
// Non-null pointers of the wrong type are outside this trusted ABI.
extern "C" {
    typedef std::uint32_t Prepare(void*,const void*);
    typedef std::uint32_t Process(void*,std::uint64_t,const void*);
    typedef std::uint32_t Service(void*);
    typedef void Stop(void*);
}

// Emit once in a provider translation unit, passing a concrete Job alias.
// Separate symbols avoid a selector or extra dispatch on the PB path.
#define MINIMIDI_JOB_V1(name, Type) \
extern "C" std::uint32_t name##_prepare(void* j,const void* s) { \
    if (!j || !s) return std::uint32_t(minimidi::processing::Result::invalid); \
    return std::uint32_t(static_cast<Type*>(j)->prepare(*static_cast<const Type::Setup*>(s))); \
} \
extern "C" std::uint32_t name##_pb(void* j,std::uint64_t b,const void* p) { \
    if (!j || !p) return std::uint32_t(minimidi::processing::Result::invalid); \
    return std::uint32_t(static_cast<Type*>(j)->pb(b,*static_cast<const Type::Ports*>(p))); \
} \
extern "C" std::uint32_t name##_rr(void* j) { \
    if (!j) return std::uint32_t(minimidi::processing::Result::invalid); \
    return std::uint32_t(static_cast<Type*>(j)->rr()); \
} \
extern "C" void name##_stop(void* j) { if (j) static_cast<Type*>(j)->stop(); }

// Portable contract probes below. All process one window, without drivers.
struct Empty {};
struct Stateless {
    using Setup = Empty;
    static constexpr bool valid(Empty) { return true; }
};
struct MidiAudio { const MidiWindow* events; Pcm* output; };

namespace detail {
inline Sample clip(std::int32_t x) {
    return x>32767 ? 32767 : x< -32768 ? -32768 : Sample(x);
}

// Apply every tied action in order before its frame. No per-voice event lists.
template<class Action, class Render>
Result timeline(const MidiAudio& ports, Action action, Render render) {
    if (!ports.events || !ports.output) return Result::invalid;
    Count frame=0;
    for (Count i=0;i<ports.events->size();++i) {
        const auto& e=(*ports.events)[i];
        while (frame<e.offset) ports.output->sample[frame++]=render();
        if (!action(e)) return Result::fault;
    }
    while (frame<32) ports.output->sample[frame++]=render();
    return Result::ok;
}
}

// One shared wavetable and prepared phase increments (one turn = 65536).
// Constant evaluation keeps concert pitch calculations off the playback path.
// Equal temperament, A4 = 440 Hz. Use only MIDI keys 0..127.
constexpr double frequency(Byte key) {
    double hz=440.0;
    constexpr double ratio=1.0594630943592953;
    while (key<69) { hz/=ratio; ++key; }
    while (key>69) { hz*=ratio; --key; }
    return hz;
}
struct Tables { Pcm wave; Count increment[128]; };
// Match this 48 kHz table to the selected rate during preparation.
constexpr Tables tuned(Pcm wave) {
    Tables result{wave,{}};
    for (Count i=0;i<128;++i)
        result.increment[i]=Count(frequency(Byte(i))*65536.0/48000.0+0.5);
    return result;
}
struct Instrument { const Tables* tables; Byte port, channel; }; // channel 0..15

// The mono kernel has no allocator, clock lookup or MIDI parsing.
struct Voice {
    Count phase;
    Byte level;
    Sample next(const Tables& t, Byte key) {
        const Sample x=t.wave.sample[phase>>11];
        phase=Count(phase+t.increment[key]);
        return Sample((std::int32_t(x)*level)/128);
    }
};

// Optional manager for one prepared (port, channel). FIFO pairing survives
// stealing. The lowest rank in each priority class wins.
namespace detail {
class Manager {
public:
    enum class Mode : Byte { free, held, pedal, tail };
    struct Slot {
        Voice voice;
        Count position, rank;
        Byte key;
        Mode mode;
    };
    struct Ledger { Count pending[128]{}; Count used=0; bool sustain=false; };
    struct Pool {
        Slot* data;
        Count size;
        Slot* begin() const { return data; }
        Slot* end() const { return data+size; }
    };
    Manager(Pool bank,Ledger& owner) : slots(bank), ledger(owner) {}
private:
    Pool slots;
    Ledger& ledger;

    // Dense ranks avoid wrapping age counters. Re-rank only on transitions.
    void remove(Slot& s) {
        if (s.mode==Mode::free) return;
        for (auto& v:slots)
            if (v.mode!=Mode::free && v.rank>s.rank) --v.rank;
        s.mode=Mode::free;
        --ledger.used;
    }
    void release(Slot& s) {
        remove(s);
        s.rank=ledger.used++;
        s.mode=Mode::tail;
    }
    Slot& choose() {
        Slot* best=slots.begin();
        for (auto& v:slots) {
            if (v.mode==Mode::free) return v;
            const bool tail=v.mode==Mode::tail;
            const bool bestTail=best->mode==Mode::tail;
            if ((tail && !bestTail) || (tail==bestTail && v.rank<best->rank)) best=&v;
        }
        return *best;
    }
    bool event(const Instrument& config,const Event& e) {
        const auto m=e.message;
        if (e.port!=config.port || (m.status&15)!=config.channel) return true;
        const auto kind=m.status>>4;
        if (kind==11 && m.a==64) {
            ledger.sustain=m.b>=64;
            if (!ledger.sustain) for (auto& s:slots) if (s.mode==Mode::pedal) release(s);
        } else if (m.release()) {
            if (ledger.pending[m.a]) --ledger.pending[m.a];
            for (auto& s:slots)
                if (s.mode==Mode::held && s.key==m.a && --s.position==0) {
                    if (ledger.sustain) s.mode=Mode::pedal;
                    else release(s);
                }
        } else if (kind==9) {
            if (ledger.pending[m.a]==UINT16_MAX) return false;
            Slot& s=choose();
            remove(s);
            s={Voice{0,Byte(m.b+1)},++ledger.pending[m.a],ledger.used++,m.a,Mode::held};
        }
        return true;
    }
    Sample render(const Tables& t) {
        std::int32_t sum=0;
        for (auto& s:slots) if (s.mode!=Mode::free) {
            sum+=s.voice.next(t,s.key);
            if (s.mode==Mode::tail) {
                if (s.voice.level<=32) remove(s);
                else s.voice.level-=32;
            }
        }
        return detail::clip(sum);
    }
public:
    Result run(const Instrument& s,const MidiAudio& ports) {
        return timeline(ports,[&](const Event& e){return event(s,e);},
                        [&]{return render(*s.tables);});
    }
};
} // namespace detail

template<Count N>
class Synth {
    static_assert(N>0);
    detail::Manager::Slot slots[N]{};
    detail::Manager::Ledger ledger{};
public:
    using Setup=Instrument;
    using Ports=MidiAudio;
    static constexpr Work work{N,0,1,1,0,false};
    static bool valid(const Setup& s) { return s.tables && s.channel<16; }
    Result process(const Setup& s,Block,const Ports& ports) {
        return detail::Manager({slots,N},ledger).run(s,ports);
    }
};

// Prepared one-shots. Key selects a clip, MIDI channel selects a lane.
// Empty clip = deliberate silence. A nonzero group cuts matching lanes.
// The kit and every referenced PCM span must remain immutable and live.
struct Clip { const Sample* data; Count frames; Byte group; };
struct Kit { const Clip* clips; Count count; Byte port; };
template<Count Lanes>
class Sampler {
    static_assert(Lanes>0 && Lanes<=16);
    struct Head { const Sample* data; Count left; Byte group; Byte level=127; };
    Head heads[Lanes]{};
public:
    using Setup=Kit;
    using Ports=MidiAudio;
    static constexpr Work work{Lanes,0,1,1,0,false};
    static bool valid(const Kit& k) {
        if (!k.clips || !k.count || k.count>128) return false;
        for (Count i=0;i<k.count;++i)
            if (k.clips[i].frames && !k.clips[i].data) return false;
        return true;
    }
    Result process(const Kit& k,Block,const Ports& ports) {
        return detail::timeline(ports,[&](const Event& e){
            const auto m=e.message;
            const unsigned lane=m.status&15;
            if (e.port!=k.port || lane>=Lanes) return true;
            auto& h=heads[lane];
            if ((m.status>>4)==11 && m.a==7) h.level=m.b;
            if ((m.status>>4)==9 && m.b) {
                const Clip c=m.a<k.count ? k.clips[m.a] : Clip{};
                if (c.group) for (auto& other:heads)
                    if (other.group==c.group) other.left=0;
                h={c.data,c.frames,c.group,h.level};
            }
            return true; // one-shots ignore all note releases
        },[&]{
            std::int32_t sum=0;
            for (auto& h:heads) if (h.left) {
                const auto x=*h.data++;
                --h.left;
                if (h.level) sum+=std::int32_t(x)*(h.level+1)/128;
            }
            return detail::clip(sum);
        });
    }
};

// MIDI only. Cap attack velocity while preserving zero releases and raw controllers.
// Output must be separate from input.
struct LimitVelocity : Stateless {
    struct Ports { const MidiWindow* input; MidiWindow* output; Byte ceiling; };
    static constexpr Work work{0,0,0,1,1,false};
    Result process(Setup,Block,const Ports& p) {
        if (!p.input || !p.output || p.input==p.output || !p.ceiling || p.ceiling>127)
            return Result::invalid;
        p.output->clear();
        for (Count i=0;i<p.input->size();++i) {
            const auto& e=(*p.input)[i];
            auto m=e.message;
            if ((m.status>>4)==9 && m.b>p.ceiling) m.b=p.ceiling;
            if (p.output->append(e.port,m,e.offset)!=Delivery::ok) return Result::fault;
        }
        return Result::ok;
    }
};

// Output may exactly alias either complete input after its last other use.
struct Mixer : Stateless {
    struct Ports { const Pcm* a; const Pcm* b; Pcm* output; };
    static constexpr Work work{0,2,1,0,0,false};
    Result process(Setup,Block,const Ports& p) {
        if (!p.a || !p.b || !p.output) return Result::invalid;
        for (Count i=0;i<32;++i)
            p.output->sample[i]=detail::clip(std::int32_t(p.a->sample[i])+p.b->sample[i]);
        return Result::ok;
    }
};

// Compile-time calculation profile. Ports stay PCM16 and Q1.15.
struct Fixed16 {
    static Sample scale(Sample x,Sample gain) {
        const std::int32_t n=std::int32_t(x)*gain+16384;
        return detail::clip(n>=0 ? n/32768 : -1-((-1-n)/32768));
    }
};
template<class Real>
struct Floating {
    static_assert(std::is_same_v<Real,float> || std::is_same_v<Real,double>);
    static Sample scale(Sample x,Sample gain) {
        const Real n=Real(x)*Real(gain)/Real(32768);
        return detail::clip(std::int32_t(n<0 ? n-Real(0.5) : n+Real(0.5)));
    }
};
// Gain supports exact in-place processing or a separate whole window.
struct Insert { const Pcm* input; Pcm* output; Sample gain; };
template<class Math=Fixed16>
struct Gain : Stateless {
    using Ports=Insert;
    static constexpr Work work{0,1,1,0,0,false};
    Result process(Setup,Block,const Ports& p) {
        if (!p.input || !p.output) return Result::invalid;
        for (Count i=0;i<32;++i) p.output->sample[i]=Math::scale(p.input->sample[i],p.gain);
        return Result::ok;
    }
};

// Non-audio PB observes clock pulses. RR offers one coalesced indicator byte.
// The owner pins a dedicated serialized TX stream through stop.
struct ClockLamp {
    struct Setup { ByteStream* tx; };
    struct Ports { const MidiWindow* input; };
    static constexpr Work work{0,0,0,1,0,true};
    static bool valid(Setup s) { return s.tx; }
    Byte light{};
    bool dirty{};
    Result process(Setup,Block,const Ports& p) {
        if (!p.input) return Result::invalid;
        for (Count i=0;i<p.input->size();++i)
            if ((*p.input)[i].message.status==0xf8) { light^=1; dirty=true; }
        return Result::ok;
    }
    Result step(Setup s) {
        if (!dirty || !s.tx->write(&light,1)) return Result::idle;
        dirty=false;
        return Result::ok;
    }
};
} // namespace processing
} // namespace minimidi
