#pragma once
#include <BNM/ClassesManagement.hpp>
#include <BNM/Defaults.hpp>
#include "core/ComponentLifecycle.hpp"
#include "core/CustomComponentRegistry.hpp"
#include "core/CustomFieldBridgeSystem.hpp"
#include "core/ManagedPool.hpp"
#include "diagnostics/DiagnosticLogging.hpp"
#include "core/NativeConstruction.hpp"
#include "engine/AbilityConversion.hpp"
#include "engine/BoardPlacement.hpp"
#include "engine/CardPoolAccess.hpp"
#include "engine/EffectGuards.hpp"
#include "engine/FighterPair.hpp"
#include "engine/SimulationChanges.hpp"
#include "engine/CustomRecordHistoryAnchor.hpp"
#include "history/RecordWriter.hpp"
#include "triggers/CustomTriggerSystem.hpp"

namespace CustomComponents::Effects::TransformExisting {
namespace Bridge=Systems::CustomFieldBridgeSystem;
using Obj=Engine::Match::Obj;
inline constexpr const char* DescriptorName="TransformCardIntoExistingCardEffectDescriptor";
inline constexpr const char* RuntimeName="TransformCardIntoExistingCardEffect";
struct Descriptor:Obj {
    Obj* SubsetQuery=nullptr; // inherited stock query slot at 0x10
    bool PluckFailSafe=false,MakeACopy=false,FirePlayTrigger=false,PluckFromDeck=false,CopyStats=false;
    BNM_CustomClass(Descriptor,
        BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","TransformCardIntoExistingCardEffectDescriptor","EngineLib.dll").Build(),
        BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","TransformIntoCardFromSubsetEffectDescriptor","EngineLib.dll").Build(),{});

    BNM_CustomField(PluckFailSafe,BNM::Defaults::Get<bool>(),"PluckFailSafe");
    BNM_CustomField(MakeACopy,BNM::Defaults::Get<bool>(),"MakeACopy");
    BNM_CustomField(FirePlayTrigger,BNM::Defaults::Get<bool>(),"FirePlayTrigger");
    BNM_CustomField(PluckFromDeck,BNM::Defaults::Get<bool>(),"PluckFromDeck");
    BNM_CustomField(CopyStats,BNM::Defaults::Get<bool>(),"CopyStats");
    void Construct(){Core::NativeConstruction::Base(this);PluckFailSafe=MakeACopy=FirePlayTrigger=PluckFromDeck=CopyStats=false;}
    void DeepCopyFrom(Obj* source,Obj* instances){
        BNM_CallCustomMethodOrigin(DeepCopyFrom,this,source,instances);
        auto* from=reinterpret_cast<Descriptor*>(source);
        MakeACopy=from && from->MakeACopy;
        FirePlayTrigger=from && from->FirePlayTrigger;
        PluckFailSafe=from && from->PluckFailSafe;
        PluckFromDeck=from && from->PluckFromDeck;
        CopyStats=from && from->CopyStats;

    }
    void HandleReturnToPool(Obj* instances){

        PluckFailSafe=MakeACopy=FirePlayTrigger=PluckFromDeck=CopyStats=false;
        BNM_CallCustomMethodOrigin(HandleReturnToPool,this,instances);
    }
    Obj* ToEffect(Obj* instances,Obj*){
        static const auto type=BNM::Class("PvZCards.Engine.Effects",RuntimeName);
        return Core::ManagedPool::Acquire(instances,type);
    }
    BNM_CustomMethod(Construct,false,BNM::Defaults::Get<void>(),".ctor");
    BNM_CustomMethod(DeepCopyFrom,false,BNM::Defaults::Get<void>(),"DeepCopyFrom",BNM::Defaults::Get<Obj*>(),BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build());
    BNM_CustomMethod(HandleReturnToPool,false,BNM::Defaults::Get<void>(),"HandleReturnToPool",BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build());
    BNM_CustomMethod(ToEffect,false,BNM::CompileTimeClassBuilder("PvZCards.Engine","Effect","EngineLib.dll").Build(),"ToEffect",
        BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build(),
        BNM::CompileTimeClassBuilder("PvZCards.Engine","Entity","EngineLib.dll").Build());
};
struct Runtime:Obj {
    std::uint8_t inherited[0x40]{};
    BNM_CustomClass(Runtime,
        BNM::CompileTimeClassBuilder("PvZCards.Engine.Effects","TransformCardIntoExistingCardEffect","EngineLib.dll").Build(),
        BNM::CompileTimeClassBuilder("PvZCards.Engine.Effects","MoveCardToLanesEffect","EngineLib.dll").Build(),{});
    void Construct(){Core::NativeConstruction::Base(this);}
    BNM_CustomMethod(Construct,false,BNM::Defaults::Get<void>(),".ctor");
};
inline bool Convert(Obj* descriptor,Obj* instances,Obj* entity,Obj*& result){
    if(!descriptor || !descriptor->klass || !descriptor->klass->name ||
       std::string_view(descriptor->klass->name)!=DescriptorName)return false;
    result=reinterpret_cast<Descriptor*>(descriptor)->ToEffect(instances,entity);
    return result!=nullptr;
}
inline const Descriptor* Options(Obj* entity){
    return reinterpret_cast<const Descriptor*>(Engine::EntityAccess::Component(entity,DescriptorName));
}
inline bool HasFallback(Obj* entity){
    const auto* options=Options(entity);
    return options && options->PluckFailSafe && options->SubsetQuery;
}
inline int Lane(Obj* card){
    static auto laneIds=BNM::Class("PvZCards.Engine.Components","LaneElement").GetField("LaneIds")
        .cast<BNM::Structures::Mono::List<int>*>();
    auto* element=Engine::EntityAccess::Component(card,"LaneElement");
    auto* lanes=element && laneIds.IsValid()?laneIds[element].Get():nullptr;
    return Engine::EntityAccess::Valid(lanes) && lanes->size==1?lanes->items->m_Items[0]:-1;
}
// Query actual owner deck entries, but copy their base definition without consuming them.
inline int DeckDefinition(Obj* model,Obj* recipient,Obj* ability,Obj* query,int lane){
    auto* pool=Engine::EntityAccess::Component(Engine::CardPoolAccess::Get(model,Engine::BoardPlacement::Owner(recipient),false),"OrderedCardPool");
    auto entries=BNM::Class("PvZCards.Engine.Components","OrderedCardPool").GetField("Entries").cast<Engine::EntityAccess::List*>();
    auto guid=BNM::Class("PvZCards.Engine.Components.Data","CardPoolEntry").GetField("Guid").cast<int>();
    auto* list=pool && entries.IsValid()?entries[pool].Get():nullptr;
    auto context=Engine::BoardPlacement::Context(model,ability,Engine::Match::Id(recipient));
    if(!Engine::EntityAccess::Valid(list)||!guid.IsValid()||!context)return -1;
    Engine::PlacementQueryContext::Scope scope({model,ability});
    const bool water=Engine::EntityAccess::Component(Engine::EntityAccess::Find(model,lane),"WaterTerrain")!=nullptr;
    std::vector<int> candidates;
    for(int i=0;i<list->size;++i){auto* entry=list->items->m_Items[i];if(!entry)continue;int id=guid[entry].Get();auto* definition=Engine::BoardPlacement::Definition(id,ability);if(!definition || !Engine::CardTypes::Fighter(definition))continue;
        if(water&&!Engine::BoardPlacement::Active(definition,"Aquatic"))continue;
        bool matches=false;auto error=BNM::TryInvoke([&]{matches=Engine::BoardPlacement::Matches(query,definition,context->Get());});
        if(!error.IsValid()&&matches)candidates.push_back(id);
    }
    const int choice=Engine::Match::Roll(recipient,int(candidates.size()));return choice>=0?candidates[choice]:-1;
}
inline bool Execute(Obj* model,Obj* effect){
    static const auto base=BNM::Class("PvZCards.Engine","Effect");
    static auto target=base.GetField("TargetId").cast<int>();
    static auto secondary=base.GetField("SecondaryTargetId").cast<int>();
    static auto definition=base.GetField("EffectEntityId").cast<int>();
    static const auto systemClass=BNM::Class("PvZCards.Core.Systems","TransformIntoCardFromSubsetSystem");
    static auto inLane=systemClass.GetMethod("TransformInLane",3).cast<void>();
    static const auto finderClass=BNM::Class("PvZCards.Core.Systems.Utilities","CardFromSubsetFinder");
    static auto find= finderClass.GetMethod("FindCard",{"subsetQuery","laneId","effect"}).cast<int>();
    static const auto historyClass=BNM::Class("PvZCards.Engine","History");
    static auto add=historyClass.GetMethod("AddRecord",{"recordType"}).cast<Obj*>();
    static const auto retireClass=BNM::Class("PvZCards.Engine.Records","RemoveDisplacedFighterRecord");
    static auto retireTarget=retireClass.GetMethod("set_TargetId",1).cast<void>();
    static const auto laneClass=BNM::Class("PvZCards.Core.Systems.Utilities","LaneModifier");
    static auto detach=laneClass.GetMethod("RemoveCardFromLane",1).cast<void>();
    static const auto destroyClass=BNM::Class("PvZCards.Core.Systems.Utilities","EntityDestroyer");
    static auto destroy=destroyClass.GetMethod("DestroyEntity",1).cast<void>();

    if(!model || !target.IsValid() || !secondary.IsValid() || !definition.IsValid() || !inLane.IsValid())return false;
    const int targetId=target[effect].Get(),donorId=secondary[effect].Get();
    auto* card=Engine::EntityAccess::Find(model,targetId);
    const int lane=Lane(card);
    auto* ability=Engine::EntityAccess::Find(model,definition[effect].Get());
    const auto* options=Options(ability);
    if(!options || lane<0 || !Engine::FighterPair::Live(model,targetId))return false;
    const bool copy=options->MakeACopy,play=options->FirePlayTrigger;
    auto* instances=Engine::Match::Instances(card);
    auto* system=Engine::Match::Provide(instances,systemClass.GetMonoType());
    auto* history=Engine::Match::Provide(instances,historyClass.GetMonoType());
    if(!system || !history)return false;

    auto* donor=Engine::EntityAccess::Find(model,donorId);
    const bool legalDonor=Engine::FighterPair::Legal(model,targetId,donorId) && Lane(donor)>=0;
    int guid=legalDonor?Engine::BoardPlacement::Guid(donor):-1;
    if(guid<0 && options->PluckFromDeck && copy && HasFallback(ability))guid=DeckDefinition(model,card,ability,options->SubsetQuery,lane);
    auto statsClass=BNM::Class("PvZCards.Core.Systems","CopyStatsSystem");
    auto statsMethod=statsClass.GetMethod("ProcessEffect",1).cast<void>();
    auto statsService=options->CopyStats&&copy&&legalDonor?Engine::Match::Service(instances,statsClass):nullptr;
    auto statsEffect=statsService?Core::ManagedPool::AcquireScoped(instances,BNM::Class("PvZCards.Engine.Effects","CopyStatsEffect")):nullptr;
    if(options->CopyStats && (!statsEffect||!statsMethod.IsValid()))return false;
    if(guid<0 && HasFallback(ability) && find.IsValid()){
        auto* finder=Engine::Match::Provide(instances,finderClass.GetMonoType());
        if(finder)guid=find[finder](options->SubsetQuery,lane,effect);
    }
    if(guid<0)return false;

    const bool consume=legalDonor && !copy;
    Obj* lanes=consume?Engine::Match::Provide(instances,laneClass.GetMonoType()):nullptr;
    Obj* destroyer=consume?Engine::Match::Provide(instances,destroyClass.GetMonoType()):nullptr;
    if(consume && (!lanes || !destroyer || !retireClass.IsValid() || !add.IsValid() ||
                   !retireTarget.IsValid() || !detach.IsValid() || !destroy.IsValid()))return false;
    const int donorLane=consume?Lane(donor):-1;
    const int donorOwner=consume?Engine::BoardPlacement::Owner(donor):-1;
    const auto before=Engine::CustomRecordHistoryAnchor::Count(history);
    const auto transformed=BNM::TryInvoke([&]{inLane[system](effect,guid,lane);});
    auto* result=Engine::EntityAccess::Find(model,targetId);
    if(transformed.IsValid() || Lane(result)!=lane || Engine::BoardPlacement::Guid(result)!=guid ||
       Engine::CustomRecordHistoryAnchor::Count(history)<=before)return false;

    if(consume){
        const auto removed=BNM::TryInvoke([&]{
            detach[lanes](donorId);
            if(Lane(donor)>=0)return;
            destroy[destroyer](donor);
        });
        if(removed.IsValid() || Engine::EntityAccess::Find(model,donorId)){
            LOG_ERR("CustomComponents/TransformExisting: transform committed but donor removal failed target=%d donor=%d",targetId,donorId);
            return false;
        }
        if(auto* vacated=add[history](retireClass.GetMonoType()))retireTarget[vacated](donorId);
        History::Record record;
        record.kind=History::Kind::TransformDonorConsumed;
        record.visual=History::VisualPolicy::NoVisual;
        record.entityId=donorId;
        record.ownerId=donorOwner;
        record.from=History::Origin::Lane;
        record.fromZoneId=donorLane;
        record.payload=History::TransformDonorPayload{donorId,targetId,donorLane};
        History::Writer::Commit(std::move(record),model,instances);
    }
    if(statsEffect){
        auto* runtime=statsEffect->Get();
        for(const char* field:{"PlayerId","EffectEntityId","EffectGroupId","SortingIndex"}){auto f=base.GetField(field).cast<int>();if(f.IsValid())f[runtime].Set(f[effect].Get());}
        auto source=base.GetField("SourceId").cast<int>();
        source[runtime].Set(targetId);target[runtime].Set(donorId);
        auto err=BNM::TryInvoke([&]{statsMethod[statsService->Get()](runtime);});
        if(err.IsValid())LOG_ERR("CustomComponents/TransformExisting: stock stat copy failed target=%d donor=%d",targetId,donorId);
    }
    Engine::SimulationChanges::Changed(model);
    if(play)Systems::CustomTriggerSystem::FireInModel("PlayTrigger",effect,model);
    CC_DIAG("CustomComponents/TransformExisting: target=%d donor=%d guid=%d consumed=%d play=%d",targetId,donorId,guid,int(consume),int(play));
    return true;
}
inline bool Prepare(const Engine::EffectGuards::Context& context){
    auto* effect=context.effect;
    if(!effect || !effect->klass || !effect->klass->name ||
       std::string_view(effect->klass->name)!=RuntimeName)return true;
    auto* model=Core::ModelRegistry::Get(Engine::RouterContext::RouterModel(context.router));
    if(!Execute(model,effect))CC_DIAG("CustomComponents/TransformExisting: no committed replacement");
    return false;
}
inline bool Initialize(){

    using K=Bridge::FieldKind;
    const auto descriptor=BNM::Class("PvZCards.Engine.Components",DescriptorName);
    const auto baseDescriptor=BNM::Class("PvZCards.Engine.Components","TransformIntoCardFromSubsetEffectDescriptor");
    const auto runtime=BNM::Class("PvZCards.Engine.Effects",RuntimeName);
    return CustomComponentRegistry::Register({DescriptorName,"PvZCards.Engine.Components","EngineLib.dll","TransformIntoCardFromSubsetEffectDescriptor","PvZCards.Engine.Components","EngineLib.dll"}) &&
        Core::ComponentLifecycle::Patch(descriptor,baseDescriptor) &&
        Core::ComponentLifecycle::Patch(runtime,BNM::Class("PvZCards.Engine.Effects","MoveCardToLanesEffect")) &&
        Bridge::Register("PvZCards.Engine.Components",DescriptorName,"PvZCards.Engine.Components","TransformIntoCardFromSubsetEffectDescriptor",
            {{"PluckFailSafe",K::Bool},{"MakeACopy",K::Bool},{"FirePlayTrigger",K::Bool},{"PluckFromDeck",K::Bool},{"CopyStats",K::Bool}},false) &&
        Core::ComponentLifecycle::PatchVirtual(descriptor,baseDescriptor,BNM::Class("PvZCards.Engine.Components","EffectDescriptor"),"ToEffect",2) &&
        Engine::AbilityConversion::Add(Convert) && Engine::EffectGuards::RegisterPreparation(Prepare,-27);
}
}
