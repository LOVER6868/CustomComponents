#pragma once
#include <optional>
namespace CustomComponents::Engine::CardStatReadPolicy {
inline constexpr std::optional<int> MissingAttack(bool card,bool health,bool faction){
    return card && health && faction ? std::optional<int>(0) : std::nullopt;
}
}
