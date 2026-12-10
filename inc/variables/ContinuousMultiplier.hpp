#pragma once
#include "variables/Multiplier.hpp"
#include "variables/DynamicAbilityValue.hpp"
#include "variables/ContinuousRefreshPolicy.hpp"
#include "core/NativeConstruction.hpp"
#include "engine/GrantPreparation.hpp"
#include "cost/CostAudit.hpp"

namespace CustomComponents::Variables::ContinuousMultipliers {
// This state is part of the engine model, so AI copies retain the multiplier
// that produced their active modifiers. A process-global cache cannot do that.
struct State : Obj {
    int Value = 0;
    bool Initialized = false;
    Str* Applied = nullptr;
    BNM_CustomClass(State,
        BNM::CompileTimeClassBuilder("PvZCards.Engine.Components", "ContinuousMultiplierState", "EngineLib.dll").Build(),
        BNM::CompileTimeClassBuilder("PvZCards.Engine.Components", "MarkerComponent", "EngineLib.dll").Build(), {});
    BNM_CustomField(Value, BNM::Defaults::Get<int>(), "Value");
    BNM_CustomField(Initialized, BNM::Defaults::Get<bool>(), "Initialized");
    BNM_CustomField(Applied, BNM::Defaults::Get<Str*>(), "Applied");
    void Construct(){Core::NativeConstruction::Base(this);}
    BNM_CustomMethod(Construct,false,BNM::Defaults::Get<void>(),".ctor");
    void DeepCopyFrom(Obj* source, Obj*) {
        const auto* state = reinterpret_cast<State*>(source);
        Value = state ? state->Value : 0;
        Initialized = state && state->Initialized;
        Reference(this,&Applied,state?state->Applied:nullptr);
    }
    void HandleReturnToPool(Obj*) { Value = 0; Initialized = false; Reference(this,&Applied,nullptr); }
    BNM_CustomMethod(DeepCopyFrom, false, BNM::Defaults::Get<void>(), "DeepCopyFrom",
        BNM::Defaults::Get<Obj*>(), BNM::CompileTimeClassBuilder("PvZCards.Engine", "InstanceManager", "EngineLib.dll").Build());
    BNM_CustomMethod(HandleReturnToPool, false, BNM::Defaults::Get<void>(), "HandleReturnToPool",
        BNM::CompileTimeClassBuilder("PvZCards.Engine", "InstanceManager", "EngineLib.dll").Build());
};
inline void (*originalCheck)(Obj*, Obj*, Obj*, const void*) = nullptr;
inline BNM::Field<Obj*> remover, systemModel;
inline BNM::Method<void> removeActive;
using ContinuousRefreshPolicy::Snapshot;
inline std::vector<int> Targets(Obj* entity){
    auto* active=Engine::EntityAccess::Component(entity,"ActiveTargets");
    static auto field=BNM::Class("PvZCards.Engine.Components","ActiveTargets").GetField("TargetIds").cast<BNM::Structures::Mono::List<int>*>();
    auto* ids=active && field.IsValid()?Core::Metadata::Bind(field,active).Get():nullptr;
    if(!Engine::EntityAccess::Valid(ids))return {};
    return {ids->items->m_Items,ids->items->m_Items+ids->size};
}
inline bool HasMultiplier(Obj* entity){return Engine::EntityAccess::Component(entity,"VariableMultiplier") || Engine::EntityAccess::Component(entity,"LevelSpentMultiplier");}
inline Snapshot Capture(Obj* entity,Obj* model,int owner,const Snapshot& previous,const Snapshot* evaluated=nullptr){
    Snapshot values;
    const bool multiplier=HasMultiplier(entity);
    const bool dynamic=DynamicAbilityValues::Spec(entity)!=nullptr;
    const int id=Engine::Match::Id(entity);
    for(int target:Targets(entity)){
        // Stock CheckContinuousEffect queues changes; it does not execute
        // the queued gameplay effects here. Reuse this check's evaluation.
        if(evaluated){auto it=evaluated->find(target);if(it!=evaluated->end()){values.emplace(target,it->second);continue;}}
        // Use the same explicit owner/recipient as the application preparation.
        // Stock has not assigned SelfId yet when CheckContinuousEffect is entered.
        Context c{model,owner,target,id};
        auto factor=multiplier?BindingFactor(c,entity):std::optional<int>(1);
        // A broken query or expression is not an empty board. Preserve the
        // last applied value until evaluation succeeds again.
        values[target]={ContinuousRefreshPolicy::ResolvedFactor(factor,previous,target),
            dynamic?DynamicAbilityValues::Evaluate(entity,c):std::nullopt};
    }
    return values;
}
static void Check(Obj* system, Obj* entity, Obj* context, const void* method) {
    if(!entity || !context || (!HasMultiplier(entity) && !DynamicAbilityValues::Spec(entity))){originalCheck(system,entity,context,method);return;}
    Obj* model=Core::Metadata::Bind(systemModel,system).Get();
    const int id=Engine::Match::Id(entity),owner=ResolveSource(model,Source(entity),id);
    if(!model || owner<0 || !Find(model,owner)){originalCheck(system,entity,context,method);return;}
    static const auto type=BNM::Class("PvZCards.Engine.Components","ContinuousMultiplierState");
    auto* state=reinterpret_cast<State*>(Engine::Match::Component(entity,type.GetMonoType(),true));
    if(!state){originalCheck(system,entity,context,method);return;}
    const auto previous=ContinuousRefreshPolicy::Decode(Text(state->Applied));
    const auto before=Capture(entity,model,owner,previous);
    if(!Core::Performance::aiDepth && before!=previous)LOG_INFO("CustomComponents/ContinuousMultiplier/CHECK: effect=%d owner=%d previous=%s current=%s",id,owner,ContinuousRefreshPolicy::Encode(previous).c_str(),ContinuousRefreshPolicy::Encode(before).c_str());
    if(ContinuousRefreshPolicy::NeedsRefresh(previous,before)){
        Obj* service=Core::Metadata::Bind(remover,system).Get();
        if(!service){originalCheck(system,entity,context,method);return;}
        // This queues stock removal effects and clears ActiveTargets. Stock
        // CheckContinuousEffect then queues replacement applications in the same
        // native continuous batch. Never invoke a second CheckDeathEffect here.
        Core::Metadata::Bind(removeActive,service)(entity);
        if(!Core::Performance::aiDepth)LOG_INFO("CustomComponents/ContinuousMultiplier/REFRESH: effect=%d owner=%d targets=%d",id,owner,int(before.size()));
    }
    originalCheck(system,entity,context,method);
    const auto applied=ContinuousRefreshPolicy::Encode(Capture(entity,model,owner,before,&before));
    if(Text(state->Applied)!=applied)Reference(state,&state->Applied,BNM::CreateMonoString(applied));
    state->Initialized=true;
}
inline std::optional<ContinuousRefreshPolicy::Entry> Scheduled(Obj* entity,int target){
    auto* state=reinterpret_cast<State*>(Engine::EntityAccess::Component(entity,"ContinuousMultiplierState"));
    if(!state || !state->Initialized)return {};
    auto values=ContinuousRefreshPolicy::Decode(Text(state->Applied));
    auto it=values.find(target);return it==values.end()?std::nullopt:std::optional(it->second);
}
inline DynamicAbilityValues::ScheduledValue ScheduledGrant(Obj* entity,int target){
    auto entry=Scheduled(entity,target);
    if(!entry)return {};
    return DynamicAbilityValues::ScheduledValue(std::in_place,entry->grant);
}
inline BNM::Class modifyCost;
inline BNM::Field<int> costDelta;
inline BNM::Field<Obj*> costModel;
inline void(*originalCost)(Obj*,Obj*,const void*)=nullptr;
// Run inside the native cost handler, not a router preparation: even a zero
// discount must let all other native handlers and end-of-group checks run.
static void Cost(Obj* system,Obj* effect,const void* method){
    Obj* model=system?Core::Metadata::Bind(costModel,system).Get():nullptr;
    const int id=Field(effect,"EffectEntityId"),target=Field(effect,"TargetId");
    Obj* ability=Find(model,id);
    auto* card=Find(model,target);
    const bool trace=CostAudit::Sample(CostAudit::applications,256);
    const auto before=trace?CostAudit::Read(card):CostAudit::Snapshot{};
    auto apply=[&]{
        const int requested=effect?Core::Metadata::Bind(costDelta,effect).Get():0;
        originalCost(system,effect,method);
        if(trace)CostAudit::Transition("APPLY",card,id,requested,before,CostAudit::Read(card));
    };
    if(!ability || !HasMultiplier(ability)){apply();return;}
    auto* descriptor=Engine::EntityAccess::Component(ability,"ModifySunCostEffectDescriptor");
    if(!descriptor){apply();return;}
    const int source=ResolveSource(model,Source(ability),id,target);
    const auto scheduled=Engine::EntityAccess::Component(ability,"Continuous")?Scheduled(ability,target):std::nullopt;
    const auto factor=scheduled?std::optional(scheduled->factor):BindingFactor({model,source,target,id,effect},ability);
    const auto amount=std::int64_t(Field(descriptor,"SunCostAmount"))*factor.value_or(0);
    if(!Core::Performance::aiDepth)LOG_INFO("CustomComponents/ContinuousMultiplier/COST: effect=%d source=%d target=%d factor=%d delta=%lld scheduled=%d",id,source,target,factor.value_or(0),static_cast<long long>(amount),int(bool(scheduled)));
    if(!amount || amount<INT32_MIN || amount>INT32_MAX){
        if(trace && !amount)CostAudit::Transition("ZERO",card,id,0,before,before);
        return;
    }
    Core::Metadata::Bind(costDelta,effect).Set(static_cast<int>(amount));
    apply();
}
// Buffs already pass through the stock MultiplierSystem. Never multiply the
// runtime attack/health deltas a second time in router preparation.
inline int(*originalCalculate)(Obj*,Obj*,int,const void*)=nullptr;
inline BNM::Field<Obj*> calculatorModel;
static int Calculate(Obj* self,Obj* effect,int context,const void* method){
    if(effect && effect->klass && std::string_view(effect->klass->name)=="BuffEffect"){
        Obj* model=Core::Metadata::Bind(calculatorModel,self).Get();
        auto* ability=Find(model,Field(effect,"EffectEntityId"));
        if(ability && HasMultiplier(ability) && Engine::EntityAccess::Component(ability,"Continuous"))
            if(auto entry=Scheduled(ability,Field(effect,"TargetId")))return entry->factor;
    }
    return originalCalculate(self,effect,context,method);
}
inline BNM::Method<void> setGrant;
inline bool PrepareGrant(Obj* model,Obj* effect){
    if(!DynamicAbilityValues::Prepare(model,effect))return false;
    if(!effect || !effect->klass || std::string_view(effect->klass->name)!="GrantAbilityEffect")return true;
    const int id=Field(effect,"EffectEntityId"),target=Field(effect,"TargetId");
    Obj* ability=Find(model,id);
    if(!ability || !Engine::EntityAccess::Component(ability,"Continuous") || !HasMultiplier(ability) || DynamicAbilityValues::Spec(ability))return true;
    auto* descriptor=Engine::EntityAccess::Component(ability,"GrantAbilityEffectDescriptor");
    if(!descriptor)return true;
    const int type=Field(descriptor,"GrantableAbilityType");
    if(type==Abilities::LaneAttacks::AlsoId || type==Abilities::LaneAttacks::OnlyId)return true;
    auto scheduled=Scheduled(ability,target);
    auto factor=scheduled?std::optional(scheduled->factor):BindingFactor({model,ResolveSource(model,Source(ability),id,target),target,id},ability);
    const auto amount=std::int64_t(Field(descriptor,"AbilityValue"))*factor.value_or(0);
    if(amount<INT32_MIN || amount>INT32_MAX)return false;
    Core::Metadata::Bind(setGrant,effect)(static_cast<int>(amount));return true;
}
inline bool Initialize() {
    DynamicAbilityValues::scheduledValue=ScheduledGrant;
    Engine::GrantPreparation::prepare=PrepareGrant;
    const auto type = BNM::Class("PvZCards.Engine.Components", "ContinuousMultiplierState");
    const auto system = BNM::Class("PvZCards.Core.Systems", "ContinuousEffectSystem");
    systemModel=system.GetField("<Model>k__BackingField").cast<Obj*>();
    remover = system.GetField("<EffectRemover>k__BackingField").cast<Obj*>();
    removeActive = BNM::Class("PvZCards.Core.Systems.Utilities", "ContinuousEffectRemover").GetMethod("RemoveActiveEffects", 1).cast<void>();
    modifyCost=BNM::Class("PvZCards.Engine.Effects","ModifySunCostEffect");
    costDelta=modifyCost.GetField("SunCostDelta").cast<int>();
    auto costSystem=BNM::Class("PvZCards.Core.Systems","ModifySunCostSystem");
    costModel=costSystem.GetField("<Entities>k__BackingField").cast<Obj*>();
    auto calculator=BNM::Class("PvZCards.Core.Systems.Utilities","MultiplierCalculator");
    calculatorModel=calculator.GetField("<Model>k__BackingField").cast<Obj*>();
    setGrant=BNM::Class("PvZCards.Engine.Effects","GrantAbilityEffect").GetMethod("set_AbilityValue",1).cast<void>();
    return setGrant.IsValid() && DynamicAbilityValues::Initialize() && type.IsValid() && systemModel.IsValid() && remover.IsValid() && removeActive.IsValid() &&
        modifyCost.IsValid() && costDelta.IsValid() && costModel.IsValid() && calculatorModel.IsValid() &&
        Core::Hooks::Install(costSystem.GetMethod("ProcessEffect",1),Cost,originalCost) &&
        Core::Hooks::Install(calculator.GetMethod("CalculateEffectEntityMultiplier",2),Calculate,originalCalculate) &&
        CustomComponentRegistry::Register({"ContinuousMultiplierState", "PvZCards.Engine.Components", "EngineLib.dll",
            "MarkerComponent", "PvZCards.Engine.Components", "EngineLib.dll"}) &&
        Core::ComponentLifecycle::Patch(type, BNM::Class("PvZCards.Engine.Components", "MarkerComponent")) &&
        Core::Hooks::Install(system.GetMethod("CheckContinuousEffect", 2), Check, originalCheck);
}
}
