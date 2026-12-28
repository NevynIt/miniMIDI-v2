#pragma once
#include <utility>
#include "../../D05/final/contract.hpp"

namespace minimidi::storage {
using hal::Status;

// One serialized owner. Elements per processing quantum, quanta per
// transfer and physical pages are independent compile-time choices.
// As in D05, const T means the device reads the buffer (recording).
template<class T,unsigned Width,unsigned Batch,unsigned Pages>
class Window {
    using Value=std::remove_const_t<T>;
    using Lane=hal::Lane<T>;
    static constexpr bool sink=std::is_const_v<T>;
    static_assert(Width && Width<=UINT32_MAX/sizeof(Value));
    static constexpr unsigned unit=Width*sizeof(Value);
    static_assert(Batch && Batch<=65535 && Batch<=UINT32_MAX/unit);
    static_assert(Pages && Pages<=65535);
    struct Page {
        alignas(4) Value samples[Width*Batch];
        Lane lane;
        std::uint16_t size=0;
        explicit Page(std::uint64_t end) noexcept : lane(samples,end) {}
    };
    Page pages[Pages];
    std::uint64_t remaining; // sink quanta before sealing, or source loop base
    const std::uint64_t end;
    std::uint64_t next;
    unsigned available=0;
    std::uint16_t media=0,local=0,at=0,full=0;
    bool loop,active=false,closed=false,error;
    static void step(std::uint16_t& i) noexcept { i=i+1u==Pages ? 0 : i+1; }

    // Recompute sink credit only at setup or page retirement.
    void credit() noexcept {
        const unsigned space=capacity-full*Batch;
        available=(remaining<space ? unsigned(remaining) : space)-at;
    }
    template<std::size_t... I>
    Window(std::uint64_t offset,std::uint64_t bytes,bool repeat,
           std::index_sequence<I...>) noexcept
        : pages{Page((void(I),offset+bytes))...},remaining(sink ? bytes/unit : offset),end(offset+bytes),
          next(offset),loop(repeat),
          error(!bytes || end<offset || offset%sizeof(Value) || bytes%unit ||
                (sink && repeat)) {
        if constexpr (sink) credit();
    }
public:
    using Request=typename Lane::Request;
    using Ticket=typename Lane::Ticket;
    using View=std::conditional_t<sink,Value*,const Value*>;
    static constexpr unsigned capacity=Batch*Pages;
    static constexpr unsigned batchBytes=Batch*unit;

    // Bind one validated object slice. For a sink bytes is the take limit.
    explicit Window(std::uint64_t offset,std::uint64_t bytes,bool repeat=false) noexcept
        : Window(offset,bytes,repeat,std::make_index_sequence<Pages>{}) {}

    bool failed() const noexcept { return error; }
    bool pending() const noexcept { return active; }
    bool done() const noexcept { return closed && !full && !active && !error; }

    // Count logical quanta across pages. For a sink this is writable
    // credit. Each page has separate storage. No partial input publication.
    unsigned ready() const noexcept {
        return error ? 0 : available;
    }
    // Null when empty. Otherwise borrow exactly Width elements, even
    // when ready() exceeds one. End the borrow before any mutating owner
    // call, including advance(), start(), finish() or close().
    View front() noexcept {
        return ready() ? pages[local].samples+at*Width : nullptr;
    }
    [[nodiscard]] bool advance() noexcept {
        if (!ready()) return false;
        --available;
        if constexpr (sink) {
            ++at;
            if (at==Batch || !available) seal();
        } else {
            if (++at==pages[local].size) {
                at=0;
                --full;
                step(local);
            }
        }
        return true;
    }

    // Seal a partial final take or stop reading. Keep draining active I/O.
    void close() noexcept {
        if (sink && closed) return;
        closed=true;
        available=0;
        if constexpr (sink) {
            if (at) seal();
        } else {
            full=0;
        }
    }

    // Reserve adapter capacity first. Only ok hands a request to the HAL.
    [[nodiscard]] Status start(Request& request,Ticket& echo) noexcept {
        if (error) return Status::failed;
        if (active) return Status::busy;
        if (sink ? !full : (closed || full==Pages)) return Status::idle;
        auto& page=pages[media];
        if constexpr (!sink) {
            const auto left=end-next;
            page.size=left<batchBytes ? left/unit : Batch;
        }
        Ticket ticket;
        const auto s=page.lane.submit(next,page.size*unit,ticket);
        if (s!=Status::accepted) { error=true; return s; }
        active=true;
        return page.lane.start(request,echo);
    }

    // Only after synchronized retirement. Pass zero on any device error.
    [[nodiscard]] Status finish(Ticket echo,std::uint64_t bytes) noexcept {
        if (!active) return Status::stale;
        auto& page=pages[media];
        const auto posted=page.lane.finish(echo,bytes);
        if (posted!=Status::ok) return posted;
        typename Lane::Ready result;
        const auto s=page.lane.poll(echo,result);
        active=false;
        if (s!=Status::ok) { error=true; return s; }
        if constexpr (sink) {
            --full;
            next+=result.bytes;
            if (!closed) credit();
        } else if (!closed) {
            ++full;
            available+=page.size;
            next+=result.bytes;
            if (next==end) {
                if (loop) next=remaining;
                else closed=true;
            }
        }
        step(media);
        return Status::ok;
    }
private:
    void seal() noexcept {
        pages[local].size=at;
        remaining-=at;
        ++full;
        at=0;
        step(local);
        if (!remaining) closed=true;
    }
};

// Optional single-writer catalogue slot. Publish only validated, immutable
// generations at a serialized boundary. Readers pin old objects separately.
template<class Image>
class Revision {
    const Image* current=nullptr;
public:
    const Image* get() const noexcept { return current; }
    [[nodiscard]] bool publish(const Image* expected,const Image& prepared) noexcept {
        if (expected!=current || &prepared==current) return false;
        current=&prepared;
        return true;
    }
    bool publish(const Image*,const Image&&)=delete;
};
}
