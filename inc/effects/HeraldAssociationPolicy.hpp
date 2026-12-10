#pragma once
#include <optional>
#include <span>
#include <vector>

namespace CustomComponents::Effects::HeraldAssociationPolicy {
// Authored HeraldEntities entries are positions in the owning card's effect
// list, not live entity IDs. Resolve against the *completed* copy's list.
inline std::optional<std::vector<int>> Resolve(std::span<const int> positions,
                                                std::span<const int> liveIds) {
    std::vector<int> result;
    result.reserve(positions.size());
    for (int position : positions) {
        if (position < 0 || static_cast<std::size_t>(position) >= liveIds.size() ||
            liveIds[position] < 0) return std::nullopt;
        result.push_back(liveIds[position]);
    }
    return result;
}
}
