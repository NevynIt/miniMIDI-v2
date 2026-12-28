// Offline design probe. Only Track::advance is a shipped movement operation.
#include <minimidi/windows.hpp>
#include <minimidi/midi.hpp>
#include <array>
#include <cassert>
#include <cstdio>
#include <initializer_list>
#ifdef NDEBUG
#error Run the review with assertions enabled
#endif
using namespace minimidi;
using Ring = Track<Pcm,8,2>;
constexpr Block limit = last_block - Ring::future;

template<class T> bool by(T& t, Block count) {
    static_assert(T::future==2);
    const Block n = t.current();
    return count <= limit - n && t.advance(n + count);
}

// Alternative seek policies on a model only. Logical labels can be negative
// for pre-roll. All valid labels fit int64_t since last_block is 2^59-1.
struct Model {
    Block now;
    std::array<int,8> cells;
    bool seek(Block target, bool pending, bool reset) {
        if (pending || target > limit) return false;
        for (int d=-5; d<=2; ++d) {
            const auto label = std::int64_t(target) + d;
            const auto old = label - std::int64_t(now);
            if (reset || old < -5 || old > 2) cells[Block(label)&7] = 0;
        }
        now = target;
        return true;
    }
};

int main() {
    Pcm a[8]{};
    Ring t;
    assert(!by(t,0) && !t.advance(0));
    assert(t.prepare(a,2998));
    t.edit(2)->add(0,123);
    assert(t.advance(3000) && t.read()->sample[0]==123);
    assert(t.advance(3000) && t.current()==3000);
    assert(!t.advance(1) && by(t,1) && t.current()==3001);
    assert(by(t,1) && t.current()==3002);
    assert(by(t,0) && !by(t,UINT64_MAX));
    assert(by(t,limit-t.current()) && !by(t,1) && !t.advance(limit+1));
    assert(t.current()==limit && !t.advance(UINT64_MAX));
    Ring changed;
    Pcm b[8]{};
    assert(changed.prepare(b,2998));
    changed.edit(2)->add(0,123);
    assert(by(changed,3000) && changed.current()==5998 && !changed.read()->sample[0]);

    // Boundary adapted from miniMIDI D02 Consumer Engineer, examples/D02/examples.cpp.
    for(bool relative : {false,true}) {
        MidiWindow cells[8]{};
        Track<MidiWindow,8,2> lane;
        assert(lane.prepare(cells,2998));
        assert(schedule(lane,96000,5,{0x90,55,96})==Delivery::ok);
        assert(relative ? by(lane,3000) : lane.advance(3000));
        assert(lane.current()==(relative?5998:3000));
        assert(lane.read()->size()==(relative?0u:1u));
    }
    unsigned cases=0;
    for (Block start : {Block(0),Block(1),Block(5),Block(13),limit}) {
        for (Block target : {Block(0),Block(1),Block(4),Block(5),Block(6),Block(12),
                             Block(13),Block(14),Block(21),limit,limit+1,UINT64_MAX}) {
            for (int hold=-6; hold<=2; ++hold) for (bool writer : {false,true}) {
                Pcm storage[8]{};
                Ring r;
                assert(r.prepare(storage,start));
                Model initial{start,{}};
                for(int d=-5; d<=2; ++d) {
                    r.edit(d)->add(0,d+6);
                    initial.cells[(start+Block(d))&7]=d+6;
                }
                const bool pending=hold!=-6;
                Ring::Ticket ticket{};
                if (pending) {
                    if (writer) {
                        auto input=r.receive(hold);
                        assert(input.data);
                        *input.data=Pcm{};
                        input.data->add(0,hold+6);
                        ticket=input.ticket;
                    }
                    else ticket=r.borrow(hold).ticket;
                    assert(ticket.id);
                }
                const bool valid=target<=limit;
                const bool retained=valid && std::int64_t(start)+hold >= std::int64_t(target)-5;
                const bool ok=valid && target>=start && (!pending || retained);
                // Treat the same input as a count on an independent ring.
                Pcm other[8]{};
                Ring counted;
                assert(counted.prepare(other,start));
                Ring::Ticket loan{};
                if(pending) loan=counted.borrow(hold).ticket;
                bool canCount=target<=limit-start && (!pending || target<=Block(hold+5));
                assert(by(counted,target)==canCount);
                assert(counted.current()==(canCount?start+target:start));
                if(pending) assert(counted.complete(loan,true));
                assert(r.advance(target)==ok);
                assert(r.current()==(ok?target:start));
                if (pending) {
                    const auto delta=std::int64_t(start)+hold-std::int64_t(r.current());
                    assert(!r.edit(delta) && bool(r.read(delta))==!writer);
                    // Synchronous mock. Failed input clears its cell, so verify
                    // the held marker via a successful, fully supplied write.
                    if(writer) {
                        // Reject a second request without touching the reservation.
                        assert(!r.borrow(0).data);
                    }
                    assert(r.complete(ticket,true) && !r.complete(ticket,true));
                }
                Model forward=initial;
                if(ok) assert(forward.seek(target,false,false));
                for(int i=0;i<8;++i)
                    assert(storage[i].sample[0]==forward.cells[i]);

                for(bool reset : {false,true}) {
                    Model m=initial;
                    bool moved=m.seek(target,pending,reset);
                    assert(moved==(valid && !pending));
                    if(!moved) assert(m.now==start && m.cells==initial.cells);
                    else {
                        assert(m.now==target);
                        // Independent oracle walks OLD offsets and checks where
                        // their labels would fall relative to the new origin.
                        for(int d=-5;d<=2;++d) {
                            auto relative=std::int64_t(start)-std::int64_t(target)+d;
                            bool keep=!reset && relative>=-5 && relative<=2;
                            assert(m.cells[(start+Block(d))&7]==(keep?d+6:0));
                        }
                    }
                }
                ++cases;
            }
        }
    }
    std::printf("%u movement cases, two seek policies each, Track=%zu Pcm=%zu\n",
                cases,sizeof(Ring),sizeof(Pcm));
}
