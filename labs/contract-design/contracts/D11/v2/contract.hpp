#pragma once
#include "../../D10/final/contract.hpp"
#include "../../D06/final/contract.hpp"

namespace minimidi::planning {
using native::Word;
using native::Rows;

// Offline views only. Resource, claim and core references are zero-based.
// Owner and field IDs map back to source paths in the workbench.
enum class Kind { exclusive, sram, external };
struct Resource { Kind kind; Word size; };
struct Claim { Word owner, resource, offset, size, alignment=1; };
struct Demand { Word owner, field, requested, capacity; };
// Source and destination are port IDs. Schema covers representation and rate.
struct Port { Word id, schema; };
struct Connection { Port source, destination; };
struct Budget { Word hz, pb, rr, service, margin; };
enum class Path { block, turn };
struct Job {
    Word owner, core;
    Path path;
    Word inclusive;
    Rows<Word> memory; // indices of all reachable memory claims, including code
};
struct Deadline {
    Word job, deferrals, delayFrames, leadFrames;
};
struct Node {
    native::Target target;
    Word rate;
    Rows<native::Module> modules;
    Rows<Resource> resources;
    Rows<Claim> claims;
    Rows<Demand> demands;
    Rows<Budget> cores;
    Rows<Job> jobs;
    Rows<Deadline> deadlines;
    Rows<Connection> connections;
};

// Exact artifact digest and collision-free registry ID of this immutable
// normalized configuration. The trusted producer must supply both independently
// of the evidence lookup. Never accept evidence from the edited document.
struct Build {
    Byte image[32];
    Word profile;
    constexpr bool matches(const Build& b) const noexcept {
        if (!profile || profile!=b.profile) return false;
        bool present=false;
        for (unsigned i=0;i<32;++i) {
            if (image[i]!=b.image[i]) return false;
            present=present || image[i]!=0;
        }
        return present;
    }
};
enum class Grade { unsupported, replay, physical };
struct Evidence { Build build; Grade grade; };
enum class Issue {
    none, malformed, catalogue, resource, range, overlap, workload, format,
    job, memory, period, block, turn, lead, stale, unsupported
};
struct Report {
    Issue issue;
    Word row=0, other=0;
    Grade grade=Grade::unsupported;
    native::Error detail=native::Error::ok;
};

// Returns the first failure in declaration order within each pass.
// No published state, heap, aliases into the report or target-side checks.
[[nodiscard]] constexpr Report assess(const Node& n,const Build& selected,
                                      const Evidence& proof) noexcept {
    if (!n.rate || !n.resources.valid() || !n.claims.valid() ||
        !n.demands.valid() || !n.cores.valid() || !n.cores.count ||
        !n.jobs.valid() || !n.deadlines.valid() || !n.connections.valid()) return {Issue::malformed};
    auto err=native::check(n.target,n.modules);
    if (err!=native::Error::ok) return {Issue::catalogue,0,0,Grade::unsupported,err};
    for (Word i=0;i<n.resources.count;++i) {
        auto r=n.resources[i];
        if (!r.size || (r.kind!=Kind::exclusive && r.kind!=Kind::sram &&
                        r.kind!=Kind::external)) return {Issue::resource,i};
    }
    for (Word i=0;i<n.claims.count;++i) {
        auto c=n.claims[i];
        if (!c.owner || c.resource>=n.resources.count || !c.size ||
            !c.alignment || (c.alignment&(c.alignment-1)) || c.offset%c.alignment)
            return {Issue::range,i};
        Word cap=n.resources[c.resource].size;
        if (c.offset>cap || c.size>cap-c.offset) return {Issue::range,i};
        for (Word j=0;j<i;++j) {
            auto a=n.claims[j];
            if (a.resource==c.resource && a.offset<c.offset+c.size &&
                c.offset<a.offset+a.size) return {Issue::overlap,i,j};
        }
    }
    for (Word i=0;i<n.demands.count;++i) {
        auto d=n.demands[i];
        if (!d.owner || !d.field || d.requested>d.capacity)
            return {Issue::workload,i,d.field};
    }
    for (Word i=0;i<n.connections.count;++i) {
        auto edge=n.connections[i];
        if (!edge.source.id || !edge.destination.id || !edge.source.schema ||
            edge.source.schema!=edge.destination.schema) return {Issue::format,i};
        for (Word k=0;k<i;++k)
            if (edge.destination.id==n.connections[k].destination.id ||
                (edge.source.id==n.connections[k].source.id &&
                 edge.source.schema!=n.connections[k].source.schema))
                return {Issue::format,i,k};
    }
    for (Word i=0;i<n.jobs.count;++i) {
        auto j=n.jobs[i];
        if (!j.owner || j.core>=n.cores.count || !j.inclusive ||
            (j.path!=Path::block && j.path!=Path::turn) ||
            !j.memory.valid() || !j.memory.count) return {Issue::job,i};
        for (Word k=0;k<i;++k)
            if (j.owner==n.jobs[k].owner &&
                (j.core!=n.jobs[k].core || j.path==n.jobs[k].path))
                return {Issue::job,i,k};
        for (Word k=0;k<j.memory.count;++k) {
            Word index=j.memory[k];
            if (index>=n.claims.count) return {Issue::memory,i,index};
            auto kind=n.resources[n.claims[index].resource].kind;
            if (kind==Kind::exclusive || (j.path==Path::block && kind!=Kind::sram))
                return {Issue::memory,i,index};
        }
    }
    for (Word i=0;i<n.cores.count;++i) {
        auto c=n.cores[i];
        Word period=timing::period(c.hz,n.rate);
        if (!period || std::uint64_t(c.pb)+c.rr+c.service+c.margin>period)
            return {Issue::period,i};
        Word left=c.pb;
        for (Word k=0;k<n.jobs.count;++k) {
            auto j=n.jobs[k];
            if (j.core!=i) continue;
            if (j.path==Path::block) {
                if (j.inclusive>left) return {Issue::block,k,i};
                left-=j.inclusive;
            } else if (j.inclusive>c.rr) return {Issue::turn,k,i};
        }
    }
    for (Word i=0;i<n.deadlines.count;++i) {
        auto d=n.deadlines[i];
        if (d.job>=n.jobs.count || n.jobs[d.job].path!=Path::turn)
            return {Issue::lead,i,d.job};
        Word turns=0;
        for (Word k=0;k<n.jobs.count;++k)
            if (n.jobs[k].core==n.jobs[d.job].core && n.jobs[k].path==Path::turn)
                ++turns;
        if ((std::uint64_t(turns)+d.deferrals+1)*32+d.delayFrames>d.leadFrames)
            return {Issue::lead,i,d.job};
    }
    if (!selected.matches(proof.build)) return {Issue::stale};
    if (proof.grade!=Grade::replay && proof.grade!=Grade::physical)
        return {Issue::unsupported};
    return {Issue::none,0,0,proof.grade};
}
}
