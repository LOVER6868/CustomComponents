#pragma once
#include "variables/Multiplier.hpp"
#include "abilities/LaneAttacks.hpp"
#include "core/NativeConstruction.hpp"
#include "core/ManagedQuery.hpp"

namespace CustomComponents::Variables::DynamicAbilityValues {
// A companion on the effect entity keeps parameters in the copied engine model,
// rather than attaching raw managed pointers to native descriptor addresses.
struct Component : Obj {
    Str* AbilityValueExpression=nullptr;
    Str* Owner=nullptr;
    Str* Aggregation=nullptr;
    Obj* OwnerQuery=nullptr;
    Obj* LaneQuery=nullptr;
    BNM_CustomClass(Component,BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","DynamicAbilityValue","EngineLib.dll").Build(),BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","MarkerComponent","EngineLib.dll").Build(),{});
    BNM_CustomField(AbilityValueExpression,BNM::Defaults::Get<Str*>(),"AbilityValueExpression");
    BNM_CustomField(Owner,BNM::Defaults::Get<Str*>(),"Owner");
    BNM_CustomField(Aggregation,BNM::Defaults::Get<Str*>(),"Aggregation");
    BNM_CustomField(OwnerQuery,QueryType(),"OwnerQuery");
    BNM_CustomField(LaneQuery,QueryType(),"LaneQuery");
    void Construct(){Core::NativeConstruction::Base(this);}
    BNM_CustomMethod(Construct,false,BNM::Defaults::Get<void>(),".ctor");
    void DeepCopyFrom(Obj* source,Obj* instances){
        auto* from=reinterpret_cast<Component*>(source);
        Reference(this,&AbilityValueExpression,from?from->AbilityValueExpression:nullptr);
        Reference(this,&Owner,from?from->Owner:nullptr);
        Reference(this,&Aggregation,from?from->Aggregation:nullptr);
        for(auto name:{"OwnerQuery","LaneQuery"}){
            auto field=BNM::Class(this).GetField(name).cast<Obj*>();
            Core::ManagedQuery::CopyOwnedField(this,field,from?field[from].Get():nullptr,instances);
        }
    }
    void HandleReturnToPool(Obj* instances){
        Reference(this,&AbilityValueExpression,nullptr);Reference(this,&Owner,nullptr);Reference(this,&Aggregation,nullptr);
        for(auto name:{"OwnerQuery","LaneQuery"})Core::ManagedQuery::ClearOwnedField(this,BNM::Class(this).GetField(name).cast<Obj*>(),instances);
    }
    BNM_CustomMethod(DeepCopyFrom,false,BNM::Defaults::Get<void>(),"DeepCopyFrom",BNM::Defaults::Get<Obj*>(),BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build());
    BNM_CustomMethod(HandleReturnToPool,false,BNM::Defaults::Get<void>(),"HandleReturnToPool",BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build());
};
inline Component* Spec(Obj* entity){return reinterpret_cast<Component*>(Engine::EntityAccess::Component(entity,"DynamicAbilityValue"));}
inline std::optional<int> Evaluate(Component* spec,Context c,int ability){
    if(!spec || !c.model || c.source<0 || !Find(c.model,c.source))return {};
    const auto expression=Text(spec->AbilityValueExpression);
    const bool lanes=ability==Abilities::LaneAttacks::AlsoId || ability==Abilities::LaneAttacks::OnlyId;
    if(spec->LaneQuery){
        if(!lanes || !expression.empty())return {};
        QueryScope scope(c);if(!scope.context)return {};
        int mask=0;
        for(auto* lane:scope.Find(spec->LaneQuery)){
            if(!Engine::EntityAccess::Component(lane,"Lane"))return {};
            const auto order=Queries::LaneTopology::Order(c.model,lane);
            if(!order || *order<0 || *order>=31)return {};
            mask|=1<<*order;
        }
        return mask;
    }
    if(expression.empty() || lanes)return {};
    const auto mode=MultiplierPolicy::ParseOwner(Text(spec->Owner));
    const auto aggregation=MultiplierPolicy::ParseAggregation(Text(spec->Aggregation,"Single"));
    auto owners=ResolveOwners(mode,aggregation,spec->OwnerQuery,c);
    if(!MultiplierPolicy::ValidOwnerCount(aggregation,owners.size()))return {};
    MultiplierPolicy::Accumulator values(aggregation);
    for(auto* owner:owners){
        auto result=Expressions::Evaluate(expression,[&](std::string_view name)->std::optional<Value>{
            if(auto value=Read(c.model,owner,name))return value;
            if(auto stat=Engine::CardStatValues::Read(owner,name))return Value{Kind::Int,{*stat}};
            return {};
        });
        if(!result)return {};values.Add(*result);
    }
    return values.Result();
}
inline std::optional<int> Evaluate(Obj* entity,Context c){
    auto* spec=Spec(entity);if(!spec)return {};
    auto* descriptor=Engine::EntityAccess::Component(entity,"GrantAbilityEffectDescriptor");
    if(!descriptor)return {};
    return Evaluate(spec,c,Field(descriptor,"GrantableAbilityType"));
}
using ScheduledValue=std::optional<std::optional<int>>;
inline ScheduledValue(*scheduledValue)(Obj*,int)=nullptr;
inline BNM::Class grantEffect;
inline BNM::Method<void> setValue;
inline bool Prepare(Obj* model,Obj* effect){
    if(!effect || !effect->klass || std::string_view(effect->klass->name)!="GrantAbilityEffect")return true;
    const int id=Field(effect,"EffectEntityId");Obj* entity=Find(model,id);
    if(!Spec(entity))return true;
    const int target=Field(effect,"TargetId");
    const int source=ResolveSource(model,Source(entity),id,target);
    // The selected recipient is not the trigger target. Evaluate each runtime
    // grant independently; continuous refresh uses the identical live context.
    const bool continuous=Engine::EntityAccess::Component(entity,"Continuous")!=nullptr;
    auto stored=continuous && scheduledValue?scheduledValue(entity,target):ScheduledValue{};
    auto value=stored?*stored:Evaluate(entity,{model,source,target,id,continuous?nullptr:effect});
    if(!value){LOG_WARN("CustomComponents/DynamicAbilityValue: unresolved effect=%d target=%d",id,target);return false;}
    const int kind=Field(effect,"GrantableAbilityType");
    if(!*value && kind==Abilities::LaneAttacks::AlsoId)return false;
    Core::Metadata::Bind(setValue,effect)(*value);
    return true;
}
inline bool Initialize(){
    using K=Bridge::FieldKind;
    auto type=BNM::Class("PvZCards.Engine.Components","DynamicAbilityValue");
    auto base=BNM::Class("PvZCards.Engine.Components","MarkerComponent");
    grantEffect=BNM::Class("PvZCards.Engine.Effects","GrantAbilityEffect");
    setValue=grantEffect.GetMethod("set_AbilityValue",1).cast<void>();
    return type.IsValid() && setValue.IsValid() &&
        CustomComponentRegistry::Register({"DynamicAbilityValue","PvZCards.Engine.Components","EngineLib.dll","MarkerComponent","PvZCards.Engine.Components","EngineLib.dll"}) &&
        Core::ComponentLifecycle::Patch(type,base) &&
        Bridge::Register("PvZCards.Engine.Components","DynamicAbilityValue","PvZCards.Engine.Components","MarkerComponent",{{"AbilityValueExpression",K::String},{"Owner",K::String},{"Aggregation",K::String}},false);
}
}
