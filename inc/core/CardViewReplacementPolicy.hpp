#pragma once
#include <cstdint>
namespace CustomComponents::Core::CardViewReplacementPolicy {
// Stock replacement is meant to operate on a mapped current view. A stale
// retirement entry belonging to another view must not wait for that current
// mapping to disappear. Never authorize a second ordinary creation here.
inline constexpr bool CanReplaceSuccessor(bool replacement, std::uintptr_t mapped,
    std::uintptr_t retiring, int outstanding, bool earlierQueued, bool mappedAlive) {
    return replacement && mapped && mappedAlive && mapped != retiring &&
           outstanding == 0 && !earlierQueued;
}
}
