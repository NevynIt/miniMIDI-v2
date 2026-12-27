#pragma once
#include <cstddef>
#include "../../D03R/final/contract.hpp"

namespace minimidi::native {
using Word = std::uint32_t;
using Byte = unsigned char;

// Offline catalogue. IDs are nonzero and interned across the selected plan.
struct Target {
    Word machine, convention, abi;
    constexpr bool matches(Target b) const noexcept {
        return machine && convention && abi && machine==b.machine &&
               convention==b.convention && abi==b.abi;
    }
};
enum class Binding : Byte { direct, context };
struct Symbol { Word name, schema; };
struct Import { Symbol symbol; bool neededAtInit=false; };
template<class T> struct Rows {
    const T* data=nullptr;
    Word count=0;
    constexpr Rows() = default;
    constexpr Rows(const T* p, Word n) : data(p),count(n) {}
    template<std::size_t N> constexpr Rows(const T (&a)[N]) : data(a),count(N) {}
    constexpr const T& operator[](Word n) const { return data[n]; }
    constexpr bool valid() const { return !count || data; }
};
struct Module {
    Target target;
    Binding binding;
    Rows<Symbol> exports;
    Rows<Import> imports;
};
enum class Error { ok, target, malformed, duplicate, missing, schema, order, space, busy, init, connect };

// Selected modules in proposed init order. Link-only edges may point either way.
constexpr Error check(Target host, Rows<Module> list) noexcept {
    if (!list.valid() || !list.count) return Error::malformed;
    for (Word i=0;i<list.count;++i) {
        const auto& m=list[i];
        if (!host.matches(m.target)) return Error::target;
        if ((m.binding!=Binding::direct && m.binding!=Binding::context) ||
            !m.exports.valid() || !m.imports.valid()) return Error::malformed;
        for (Word j=0;j<m.exports.count;++j) {
            auto s=m.exports[j];
            if (!s.name || !s.schema) return Error::malformed;
            for (Word k=0;k<=i;++k)
                for (Word l=0;l<(k==i ? j : list[k].exports.count);++l)
                    if (list[k].exports[l].name==s.name) return Error::duplicate;
        }
    }
    for (Word i=0;i<list.count;++i)
        for (Word j=0;j<list[i].imports.count;++j) {
            auto r=list[i].imports[j];
            if (!r.symbol.name || !r.symbol.schema) return Error::malformed;
            bool found=false;
            for (Word k=0;k<list.count;++k) {
                auto out=list[k].exports;
                for (Word l=0;l<out.count;++l) {
                    if (out[l].name!=r.symbol.name) continue;
                    if (out[l].schema!=r.symbol.schema) return Error::schema;
                    if (r.neededAtInit && k>=i) return Error::order;
                    found=true;
                }
            }
            if (!found) return Error::missing;
        }
    return Error::ok;
}

constexpr Word units(Word bytes) noexcept { return bytes/2048 + (bytes%2048!=0); }
constexpr Word cells(Word bytes) noexcept { return bytes/64 + (bytes%64!=0); }

// One fully linked contiguous residence. All offsets are resolved offline.
// plan identifies the entire verified placement including binding models.
struct Image {
    Target target;
    Word plan, base, resident;
    Rows<Byte> payload; // initialized prefix followed in RAM by zero fill
};
struct Pool {
    Target host;
    Word plan, base, bytes;
    Byte* ram;
    constexpr Error fits(const Image& x) const noexcept {
        if (!host.matches(x.target) || !plan || plan!=x.plan || base!=x.base)
            return Error::target;
        if (!ram || base%64 || !x.payload.valid() || !x.resident ||
            x.payload.count>x.resident) return Error::malformed;
        if (!bytes || bytes-1>UINT32_MAX-base || units(x.resident)>bytes/2048)
            return Error::space;
        return Error::ok;
    }
};

// Local setup follows D03R. Optional connect runs after all local setups.
// Providers unwind partial prepare failures themselves. Stop also handles a
// successful setup that never connected. All hooks are stopped, nonthrowing.
struct Instance {
    void* state;
    const void* setup;
    processing::Prepare* prepare;
    processing::Stop* stop;
    processing::Service* connect=nullptr;
};

// Exclusive owner of one reservation. Serialize, never reenter. Construct
// actual C++ objects separately. No instruction execution from byte arrays.
class Slot {
    enum class Phase : Byte { empty, staged, active };
    Phase phase=Phase::empty;
    Rows<Instance> live{};
    void release(Word n) noexcept {
        while (n) {
            const auto& x=live[--n];
            x.stop(x.state);
        }
        live={};
        phase=Phase::empty;
    }
public:
    Slot()=default;
    Slot(const Slot&)=delete;
    Slot& operator=(const Slot&)=delete;
    bool active() const noexcept { return phase==Phase::active; }

    // Verified input, descriptors and output are disjoint. Pool maps base.
    [[nodiscard]] Error stage(Pool pool,const Image& x) noexcept {
        if (phase!=Phase::empty) return Error::busy;
        auto e=pool.fits(x);
        if (e!=Error::ok) return e;
        Word i=0;
        for (;i<x.payload.count;++i) pool.ram[i]=x.payload[i];
        for (;i<x.resident;++i) pool.ram[i]=0;
        phase=Phase::staged;
        return Error::ok;
    }
    // A pure library can have zero instances. Keep rows pinned until stop.
    [[nodiscard]] Error activate(Rows<Instance> rows) noexcept {
        if (phase!=Phase::staged) return Error::order;
        if (!rows.valid()) return Error::malformed;
        for (Word i=0;i<rows.count;++i) {
            const auto& x=rows[i];
            if (!x.state || !x.prepare || !x.stop) return Error::malformed;
        }
        live=rows;
        for (Word i=0;i<rows.count;++i) {
            const auto& x=rows[i];
            if (x.prepare(x.state,x.setup)!=0) { release(i); return Error::init; }
        }
        for (Word i=0;i<rows.count;++i) {
            const auto& x=rows[i];
            if (x.connect && x.connect(x.state)!=0) { release(rows.count); return Error::connect; }
        }
        phase=Phase::active;
        return Error::ok;
    }
    // Retire all users before stop, including callbacks, transfers and peers.
    void stop() noexcept { release(live.count); }
};
}
