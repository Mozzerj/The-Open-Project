// Host systems page through a frozen publication without allocating or copying private rows.
// Callers supply an authority-owned visibility filter and its revocation generation.
#pragma once
#include "commands.hpp"

namespace top {
struct Cursor {
    std::uint64_t world{},revision{},grant{};
    std::size_t next{};
};
struct Page {
    Admission status;
    std::size_t written{};
    bool more{};
};
template<class Rows,class Filter>
Page readTargets(const Rows& rows,std::uint64_t world,std::uint64_t revision,
                 std::uint64_t grant,Cursor& cursor,std::span<EntityTarget> output,const Filter& visible) {
    if(!grant || (cursor.world && cursor.grant!=grant)) return {Admission::denied};
    if(cursor.world && (cursor.world!=world || cursor.revision!=revision))
        return {Admission::staleRevision};
    if(output.empty() || cursor.next>rows.size()) return {Admission::invalidInput};
    auto next=cursor.next;
    std::size_t n=0;
    while(next<rows.size() && n<output.size()) {
        const auto& row=rows[next++];
        if(visible(row.handle)) output[n++]={row.handle,revision};
    }
    cursor={world,revision,grant,next};
    return {Admission::accepted,n,next<rows.size()};
}
}
