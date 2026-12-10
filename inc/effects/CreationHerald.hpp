#pragma once
#include "diagnostics/DiagnosticLogging.hpp"
#include "engine/MatchAccess.hpp"
#include "engine/EntityAccess.hpp"
#include "core/MetadataBinding.hpp"
#include "core/Performance.hpp"
#include "effects/HeraldAssociationRepair.hpp"
#include <unordered_set>

namespace CustomComponents::Effects::CreationHerald {
using Obj=Engine::Match::Obj;

// The stock creation notification carries the new card ID and the source ID,
// but leaves out the producing effect entity that owns HeraldEntities.
inline void Apply(Obj* model,Obj* card,Obj* effect,Obj* instances,Obj* effects){
    if(!model || !card || !effect || !effect->klass)return;
    const std::string_view kind=effect->klass->name;
    if(kind!="CreateCardEffect" && kind!="CreateCardFromSubsetEffect")return;

    static auto definition=BNM::Class("PvZCards.Engine","Effect").GetField("EffectEntityId").cast<int>();
    static const auto herald=BNM::Class("PvZCards.Core.Systems","HeraldSystem");
    static auto check=herald.GetMethod("CheckForHeraldAbilities",{"effect","effectEntityId","targetId"}).cast<void>();
    if(!definition.IsValid() || !check.IsValid())return;
    const int effectId=Core::Metadata::Bind(definition,effect).Get();
    auto* ability=Engine::EntityAccess::Find(model,effectId);
    auto* association=Engine::EntityAccess::Component(ability,"HeraldEntities");
    if(!association)return;
    const int owner=HeraldAssociationRepair::Owner(ability);
    auto* ids=HeraldAssociationRepair::Ids(association);
    // Preflight the entire association before the native method can queue a
    // prefix. Never reinterpret stale template IDs as arbitrary live entities.
    auto* ownerCard=Engine::EntityAccess::Find(model,owner);
    auto* owned=HeraldAssociationRepair::Ids(Engine::EntityAccess::Component(ownerCard,"EffectEntities"));
    const auto reject=[&](int id,const char* reason){
        if(!Core::Performance::aiDepth)LOG_WARN("CustomComponents/CreationHerald/INVALID_ASSOCIATION: effect=%d card=%d herald=%d reason=%s",effectId,Engine::Match::Id(card),id,reason);
    };
    if(!Engine::EntityAccess::Valid(ids) || !Engine::EntityAccess::Valid(owned)){reject(-1,"missing-list");return;}
    if(!ids->size)return;
    std::unordered_set<int> seen;
    for(int i=0;i<ids->size;++i){
        const int id=ids->items->m_Items[i];
        auto* row=Engine::EntityAccess::Find(model,id);
        bool member=false;
        for(int j=0;j<owned->size;++j)if(owned->items->m_Items[j]==id){member=true;break;}
        if(!row || !member || HeraldAssociationRepair::Owner(row)!=owner || !seen.insert(id).second){reject(id,"invalid-live-reference");return;}
        if(Engine::EntityAccess::Component(row,"PrimaryTargets")){reject(id,"existing-primary-targets");return;}
    }
    // The factory registers EffectSystems as handlers, not necessarily as
    // explicit injector bindings. Resolve/inject using the producing placer.
    static const auto instanceField=herald.GetField("<Instances>k__BackingField").cast<Obj*>();
    static const auto modelField=herald.GetField("<Model>k__BackingField").cast<Obj*>();
    static const auto queueField=herald.GetField("<Effects>k__BackingField").cast<Obj*>();
    static const auto creatorField=herald.GetField("<EffectCreator>k__BackingField").cast<Obj*>();
    auto service=instances && effects?Engine::Match::Service(instances,herald):nullptr;
    auto* system=service?service->Get():nullptr;
    const int cardId=Engine::Match::Id(card);
    if(!system || !instanceField.IsValid() || Core::Metadata::Bind(instanceField,system).Get()!=instances || !modelField.IsValid() || !queueField.IsValid() || !creatorField.IsValid() ||
       Core::Metadata::Bind(modelField,system).Get()!=model ||
       Core::Metadata::Bind(queueField,system).Get()!=effects ||
       !Core::Metadata::Bind(creatorField,system).Get()){
        if(!Core::Performance::aiDepth)LOG_WARN("CustomComponents/CreationHerald/SERVICE_UNAVAILABLE: effect=%d card=%d",effectId,cardId);
        return;
    }
    if(!Core::Performance::aiDepth)LOG_INFO("CustomComponents/CreationHerald/CREATE_QUEUE: effect=%d card=%d",effectId,cardId);
    // Do not retry on exception: the native method may already have queued
    // a prefix of the authored heralds.
    Core::Metadata::Bind(check,system)(effect,effectId,cardId);
    if(!Core::Performance::aiDepth)LOG_INFO("CustomComponents/CreationHerald/QUEUED: effect=%d card=%d",effectId,cardId);
}
}
