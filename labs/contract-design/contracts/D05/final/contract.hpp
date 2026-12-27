#pragma once
#include "../../D01/final/contract.hpp"
#include "../../D04R/final/contract.hpp"

namespace minimidi::hal {
using calls::Status;

// Optionally include D02 explicitly for Endpoint<MidiWindow>,
// Endpoint<ByteStream> or Endpoint<Controls<N>>. One duplex Endpoint
// owns rx and tx under one attach generation. Audio uses one D01
// Track<Pcm,...> per channel and direction. Receive or borrow a slot
// and complete it after retirement. Serialize all owner calls.
// One ordered control window per direction per D02 Endpoint session.
// Axis and contact coordinates are 0..65535. Delta uses signed counts,
// button and gate use 0/1, CV uses calibrated signed microvolts.
// IDs and supported kinds are bound per endpoint. Preserve same-frame edges.
enum class Kind : std::uint8_t { axis, delta, button, gate, touch, move, lift, microvolts };
struct Control {
    std::int32_t x;
    std::uint16_t y;
    std::uint16_t id;
    std::uint8_t offset;
    Kind kind;
};
template<unsigned N>
class Controls {
    static_assert(N && N<=65535);
    Control events[N]{};
    std::uint16_t used=0;
public:
    static constexpr unsigned capacity=N;
    unsigned size() const noexcept { return used; }
    const Control& operator[](unsigned i) const noexcept { return events[i]; } // i<size()
    void clear() noexcept { used=0; } // after last reader
    // Reject before mutation. Reserve release capacity before accepting downs.
    [[nodiscard]] Status append(Kind k,unsigned id,std::int32_t x,
                                unsigned offset=0,unsigned y=0) noexcept {
        if (id>65535 || offset>=32 || y>65535 ||
            (used && offset<events[used-1].offset)) return Status::invalid;
        switch (k) {
            case Kind::axis: if (y) return Status::invalid; [[fallthrough]];
            case Kind::touch: case Kind::move: case Kind::lift:
                if (x<0 || x>65535) return Status::invalid;
                break;
            case Kind::button: case Kind::gate:
                if (y || (x!=0 && x!=1)) return Status::invalid;
                break;
            case Kind::delta: case Kind::microvolts:
                if (y) return Status::invalid;
                break;
            default: return Status::invalid;
        }
        if (used==N) return Status::busy;
        events[used++]={x,std::uint16_t(y),std::uint16_t(id),std::uint8_t(offset),k};
        return Status::ok;
    }
};

// One prepared range channel per independent in-flight buffer and object
// generation. Input fills writable storage. Output borrows immutable bytes.
// Construct during stopped setup or verify startup runs static constructors.
// The caller pins the array for the channel lifetime. No overlapping writers.
// Owner calls only, including completion after a synchronized device return.
template<class T>
class Lane {
    using Element=std::remove_const_t<T>;
    static_assert(std::is_same_v<Element,std::uint8_t> || std::is_same_v<Element,std::int16_t>);
public:
    struct Request { std::uint64_t offset; T* data; std::uint32_t bytes; };
private:
    // The pinned pointer never changes. Queue only the object offset.
    using Pool=calls::Queue<std::uint64_t,std::uint32_t,1>;
public:
    using Ticket=typename Pool::Ticket;
    struct Ready { const Element* data; std::uint32_t bytes; };
    // extent is the prepared object's byte length. For a display, one tile.
    template<std::size_t N>
    Lane(T (&storage)[N],std::uint64_t extent) noexcept
        : limit(extent),data(storage),capacity(sizeof storage) {
        static_assert(sizeof storage<=UINT32_MAX);
    }

    // Counts and object-relative offsets in bytes, aligned to whole
    // elements. PCM requires native representation.
    // End all prior reads before submitting. Acceptance revokes old views.
    // Busy or invalid leaves the ticket and any published view unchanged.
    [[nodiscard]] Status submit(std::uint64_t offset,std::uint64_t bytes,
                                Ticket& ticket) noexcept {
        if (!bytes || offset%sizeof(T) || bytes%sizeof(T) || bytes>capacity ||
            offset>limit || bytes>limit-offset)
            return Status::invalid;
        const auto status=pool.submit(offset,ticket);
        if (status==Status::accepted) expected=std::uint32_t(bytes);
        return status;
    }
    // Reserve hardware space first. Only pass a successful dispatch to HAL.
    [[nodiscard]] Status start(Request& request,Ticket& echo) noexcept {
        const auto status=pool.start(request.offset,echo);
        if (status==Status::ok) {
            request.data=data;
            request.bytes=expected;
        }
        return status;
    }
    // Echo the exact ticket after confirmed quiescence and memory visibility.
    // Exact transfers only. A short completion posts failure, with no prefix.
    // Return ok means the outcome was posted. The caller learns it via poll.
    [[nodiscard]] Status finish(Ticket echo,std::uint64_t transferred) noexcept {
        return transferred==expected ? pool.finish(echo,expected) : pool.fail(echo);
    }
    // Launch refused, cancelled, removed or failed. Queued work must first
    // be started without launch. Timeout alone never authorizes failure.
    [[nodiscard]] Status fail(Ticket echo) noexcept { return pool.fail(echo); }

    // Fresh scratch per poll. Only ok exposes a range. Terminal poll consumes
    // the ticket. An output acknowledgement is not a storage flush.
    [[nodiscard]] Status poll(Ticket ticket,Ready& out) noexcept {
        out={};
        const auto status=pool.poll(ticket,out.bytes);
        if (status==Status::ok) out.data=data;
        return status;
    }
private:
    const std::uint64_t limit;
    T* const data;
    const std::uint32_t capacity;
    std::uint32_t expected=0;
    Pool pool;
};
using Input=Lane<std::uint8_t>;
using Output=Lane<const std::uint8_t>;

// Prepared logical image or tile. Byte stride includes padding. The adapter
// owns placement, refresh and wire order. Freeze through Output retirement.
enum class Format { mono, rgb565, rgb };
template<unsigned W,Format F>
constexpr std::size_t rowBytes() {
    static_assert(W && W<=65535);
    static_assert(F==Format::mono || F==Format::rgb565 || F==Format::rgb);
    return F==Format::mono ? (W+7)/8 : W*(F==Format::rgb565 ? 2 : 3);
}
template<unsigned W,unsigned H,Format F,std::size_t Stride=rowBytes<W,F>()>
struct Pixels {
    static_assert(H && H<=65535 && Stride>=rowBytes<W,F>() && Stride<=UINT32_MAX/H);
    static constexpr unsigned width=W, height=H, stride=Stride;
    static constexpr Format format=F;
    std::uint8_t bytes[Stride*H]{};
    // RGB888 input. Mono packs MSB first, any nonblack is on.
    // RGB565 is little endian, RGB uses R,G,B bytes.
    [[nodiscard]] bool put(unsigned x,unsigned y,std::uint8_t r,std::uint8_t g,std::uint8_t b) noexcept {
        if (x>=W || y>=H) return false;
        std::uint8_t* row=bytes+y*Stride;
        if constexpr (F==Format::mono) {
            const std::uint8_t mask=std::uint8_t(128u>>(x%8));
            if (r||g||b) row[x/8]|=mask;
            else row[x/8]&=std::uint8_t(~mask);
        } else if constexpr (F==Format::rgb565) {
            const auto v=((r>>3)<<11)|((g>>2)<<5)|(b>>3);
            row[2*x]=std::uint8_t(v);
            row[2*x+1]=std::uint8_t(v>>8);
        } else {
            row[3*x]=r;
            row[3*x+1]=g;
            row[3*x+2]=b;
        }
        return true;
    }
};
}
