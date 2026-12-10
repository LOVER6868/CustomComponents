#pragma once
#include <limits>
#include <cstdint>
#include <string>
#include <optional>
#include <string_view>
#include <BNM/Class.hpp>
#include <BNM/Field.hpp>
#include <BNM/Method.hpp>
#include <BNM/Utils.hpp>
#include "abilities/NumericAbilityPolicy.hpp"
#include "core/MetadataBinding.hpp"
#include "core/ManagedRuntime.hpp"
#include "log.h"

namespace CustomComponents::NumericAbility {
    inline BNM::Class valueClass, modifierClass;
    inline BNM::Field<void*> instancesField, modifiersField;
    inline BNM::Field<int> originalAmount, additiveAmount, durationField, activationField;
    inline BNM::Field<BNM::Structures::Mono::String*> groupField;
    inline BNM::Method<void*> acquire;
    inline BNM::Method<void> addModifier, removeModifier, returnModifiers, copyValue;
    inline BNM::Method<int> calculate;

    inline bool Initialize() {
        valueClass = BNM::Class("PvZCards.Engine.Components.Data", "ModifiableInt");
        modifierClass = BNM::Class("PvZCards.Engine.Components.Data", "IntModifier");
        auto entity = BNM::Class("PvZCards.Engine", "Entity");
        auto manager = BNM::Class("PvZCards.Engine", "InstanceManager");
        auto calculator = BNM::Class("PvZCards.Engine.Utilities", "ModifiableIntCalculator");
        if (!valueClass.IsValid() || !modifierClass.IsValid() || !entity.IsValid() ||
            !manager.IsValid() || !calculator.IsValid()) return false;
        instancesField = entity.GetField("InstanceManager");
        modifiersField = valueClass.GetField("Modifiers");
        originalAmount = modifierClass.GetField("OriginalAmount");
        additiveAmount = modifierClass.GetField("AdditiveAmount");
        durationField = modifierClass.GetField("Duration");
        activationField = modifierClass.GetField("ActivationTime");
        groupField = modifierClass.GetField("GroupId");
        acquire = manager.GetMethod("Acquire", 2);
        addModifier = valueClass.GetMethod("AddModifier", 1);
        removeModifier = valueClass.GetMethod("RemoveModifier", 2);
        calculate = calculator.GetMethod("CalculateValue", 1);
        returnModifiers = valueClass.GetMethod("ReturnModifiersToPool", 1);
        copyValue = valueClass.GetMethod("DeepCopyFrom", 2);
        return instancesField.IsValid() && modifiersField.IsValid() && originalAmount.IsValid() &&
            additiveAmount.IsValid() && durationField.IsValid() && activationField.IsValid() &&
            groupField.IsValid() && acquire.IsValid() && addModifier.IsValid() &&
            removeModifier.IsValid() && calculate.IsValid() && returnModifiers.IsValid() && copyValue.IsValid();
    }
    inline void* NewValue() {
        auto ctor = valueClass.GetMethod(".ctor", 0).cast<void>();
        if (!ctor.IsValid()) return nullptr;
        auto* value = valueClass.CreateNewInstance();
        if (value) ctor[value]();
        return value;
    }
    // Every modifier is a signed native IntModifier, including explicit zero.
    inline bool Append(void* instances, void* value, int ability, int source, int duration,
                       int requested, int delta) {
        if (!instances || !value) return false;
        auto* modifier = Core::Metadata::Bind(acquire,instances)(modifierClass.GetMonoType(), true);
        if (!modifier) return false;
        Core::ManagedRuntime::Root root(static_cast<BNM::IL2CPP::Il2CppObject*>(modifier));
        auto* group=BNM::CreateMonoString(Group(ability, source));
        auto bound=Core::Metadata::Bind(groupField,modifier);
        if(Core::ManagedRuntime::writeBarrier){
            Core::ManagedRuntime::writeBarrier(static_cast<BNM::IL2CPP::Il2CppObject*>(modifier),
                reinterpret_cast<void**>(bound.GetPointer()),reinterpret_cast<BNM::IL2CPP::Il2CppObject*>(group));
        }else bound.Set(group);
        Core::Metadata::Bind(originalAmount,modifier).Set(requested);
        Core::Metadata::Bind(additiveAmount,modifier).Set(delta);
        Core::Metadata::Bind(durationField,modifier).Set(duration);
        Core::Metadata::Bind(activationField,modifier).Set(0);
        Core::Metadata::Bind(addModifier,value)(modifier);
        return true;
    }
    inline bool HasModifiers(void* value) {
        auto* list = value ? Core::Metadata::Bind(modifiersField,value).Get() : nullptr;
        if(!list)return false;
        auto count=BNM::Class(static_cast<BNM::IL2CPP::Il2CppObject*>(list)).GetMethod("get_Count",0).cast<int>();
        return count.IsValid() && ActiveRows(count[list]());
    }
    inline bool Apply(void* entity, void* value, int ability, int source, int duration,
                      int requested, Operation operation, int baseOffset = 0) {
        if (!entity || !value) return false;
        auto* instances = Core::Metadata::Bind(instancesField,entity).Get();
        if (!instances) return false;
        const auto current=calculate(value);
        const auto delta = CheckedDelta(requested,current,baseOffset,operation);
        if (!delta) {
            LOG_ERR("CustomComponents/GrantAbility: modifier overflow"); return false;
        }
        return Append(instances,value,ability,source,duration,requested,*delta);
    }
    // Reverse iteration allows native RemoveModifier to remove AND pool each entry.
    // GroupId is managed state: native deep copies preserve source identity.
    inline void Remove(void* entity, void* value, int ability, int duration,
                       int source = 0, bool allSources = false) {
        if (!entity || !value) return;
        auto instancesMetadata=instancesField;auto modifiersMetadata=modifiersField;
        auto durationMetadata=durationField;auto groupMetadata=groupField;auto remove=removeModifier;
        auto* instances = instancesMetadata[entity].Get();
        auto* list = modifiersMetadata[value].Get();
        if (!instances || !list) return;
        BNM::Class listClass(static_cast<BNM::IL2CPP::Il2CppObject*>(list));
        auto count = listClass.GetMethod("get_Count", 0).cast<int>();
        auto item = listClass.GetMethod("get_Item", 1).cast<void*>();
        if (!count.IsValid() || !item.IsValid()) return;
        for (int i = count[list]() - 1; i >= 0; --i) {
            auto* modifier = item[list](i);
            if (!modifier || durationMetadata[modifier].Get() != duration) continue;
            auto* group = groupMetadata[modifier].Get();
            if (!group) continue;
            const auto text = group->str();
            if (MatchesGroup(text, ability, source, allSources))
                remove[value](modifier, instances);
        }
    }
}
