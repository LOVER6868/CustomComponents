#pragma once
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
namespace CustomComponents::NumericAbility {
    // Vanilla StatModOperation values. None/omitted means Add in this extension.
    enum class Operation : int { None = 0, Set = 1, Add = 2 };
    // Authored ModifyOperation strings, with the pre-existing default of Add.
    inline std::optional<Operation> ParseOperation(std::string_view value) {
        if(value=="Set" || value=="1")return Operation::Set;
        if(value.empty() || value=="Add" || value=="2" || value=="None" || value=="0")return Operation::Add;
        return {};
    }
    inline std::string Group(int ability, int source) {
        return "CustomComponents/GrantAbility/" + std::to_string(ability) + "/" + std::to_string(source);
    }
    inline int64_t Delta(int requested, int current, int baseOffset, Operation operation) {
        return operation == Operation::Set
            ? static_cast<int64_t>(requested) - current - baseOffset
            : static_cast<int64_t>(requested);
    }
    inline bool MatchesGroup(std::string_view text, int ability, int source, bool allSources) {
        if (!allSources) return text == Group(ability, source);
        return text.starts_with("CustomComponents/GrantAbility/" + std::to_string(ability) + "/");
    }
    inline std::optional<int> CheckedDelta(int requested,int current,int baseOffset,Operation operation){
        const auto delta=Delta(requested,current,baseOffset,operation);
        const auto total=static_cast<int64_t>(current)+delta;
        if(delta<std::numeric_limits<int>::min() || delta>std::numeric_limits<int>::max() ||
           total<std::numeric_limits<int>::min() || total>std::numeric_limits<int>::max())return {};
        return static_cast<int>(delta);
    }
    inline constexpr bool ActiveRows(int count){return count>0;}
}
