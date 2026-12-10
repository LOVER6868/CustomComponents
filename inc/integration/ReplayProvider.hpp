#pragma once
// Optional: compiled only when Bloom/MatchRecorder is installed.
// No reverse dependency: removing MatchRecorder leaves CustomComponents unchanged.
#include <matchrecorder/replay_api.h>
#include "integration/ReplayVisualProvider.hpp"
#include <matchrecorder/store.h>
#include "core/CustomFieldBridgeSystem.hpp"
#include "core/AbilityRegistry.hpp"
#include "core/CustomComponentRegistry.hpp"
#include "engine/SimulationChanges.hpp"
#include "history/Serialization.hpp"
#include "core/FrontendTickDispatcher.hpp"
#include "core/SceneViewContext.hpp"
#include "engine/MatchAccess.hpp"
#include "engine/HandPlayability.hpp"
#include <BNM/BasicMonoStructures.hpp>
#include <BNM/Class.hpp>
#include <BNM/Field.hpp>
#include <BNM/Exceptions.hpp>
#include <cstdint>
#include <cmath>
#include <string>
#include <atomic>
#include <chrono>
#include <log.h>

namespace CustomComponents::Integration::ReplayProvider {
using Obj=BNM::IL2CPP::Il2CppObject;
using List=BNM::Structures::Mono::List<Obj*>;
inline std::atomic<bool> historyDirty{false};
inline void FlushHistory(){
    if(!historyDirty.exchange(false))return;
    Obj* mapper=Core::SceneViewContext::RootedMapper();
    static auto field=BNM::Class("PvZCards.Game","EntityViewMapper").GetField("<EntityModel>k__BackingField").cast<Obj*>();
    if(mapper && field.IsValid())MatchRecorder::ExtensionStateSettled(field[mapper].Get());
}
inline bool Capture(void* rawModel,std::string& json){
    auto* model=reinterpret_cast<Obj*>(rawModel);
    if(!model)return false;
    static auto entitiesField=BNM::Class("PvZCards.Engine","EntityModel")
        .GetField("Entities").cast<List*>();
    auto ef=entitiesField;
    List* entities=ef.IsValid()?ef[model].Get():nullptr;
    if(!entities || entities->GetSize()<0 || entities->GetSize()>5000)return false;
    json="{\"extensionVersion\":1,\"abilities\":[";
    bool firstAbility=true;
    AbilityRegistry::ForEach([&](const AbilityDescriptor& item){
        if(!firstAbility)json+=',';
        firstAbility=false;
        json+="{\"id\":"+std::to_string(item.id)+",\"name\":"+
            MatchRecorder::JsonString(item.name?item.name:"")+",\"storage\":"+
            std::to_string(static_cast<int>(item.storage))+"}";
    });
    json+="],\"schemas\":[";
    bool firstSchema=true;
    for(const auto& schema:Systems::CustomFieldBridgeSystem::schemas){
        if(!firstSchema)json+=',';
        firstSchema=false;
        json+="{\"type\":"+MatchRecorder::JsonString(schema.namespaze+"."+schema.typeName)+",\"fields\":[";
        bool firstField=true;
        for(const auto& field:schema.fields){
            if(!firstField)json+=',';
            firstField=false;
            json+="{\"name\":"+MatchRecorder::JsonString(field.name)+",\"kind\":"+
                std::to_string(static_cast<int>(field.kind))+"}";
        }
        json+="]}";
    }
    json+="],\"entities\":[";
    bool firstEntity=true;
    for(auto* entity:entities->ToVector()){
        if(!entity)continue;
        std::string components;
        bool firstComponent=true;
        for(auto& schema:Systems::CustomFieldBridgeSystem::schemas){
            auto type=BNM::Class(schema.namespaze,schema.typeName);
            if(!type.IsValid())continue;
            Obj* component=Engine::Match::Component(entity,type.GetMonoType());
            if(!component)continue;
            if(!firstComponent)components+=',';
            firstComponent=false;
            components+="{\"type\":"+MatchRecorder::JsonString(schema.namespaze+"."+schema.typeName)+",\"values\":{";
            bool firstValue=true;
            for(auto& field:schema.fields){
                const auto value=Systems::CustomFieldBridgeSystem::ReadValue(component,field);
                if(!value.present)continue;
                if(!firstValue)components+=',';
                firstValue=false;
                components+=MatchRecorder::JsonString(field.name)+":";
                switch(field.kind){
                    case Systems::CustomFieldBridgeSystem::FieldKind::Bool:
                        components+=(value.value.boolValue?"true":"false");break;
                    case Systems::CustomFieldBridgeSystem::FieldKind::Int32:
                        components+=std::to_string(value.value.intValue);break;
                    case Systems::CustomFieldBridgeSystem::FieldKind::Float:
                        components+=(std::isfinite(value.value.floatValue) ? std::to_string(value.value.floatValue) : "null");break;
                    case Systems::CustomFieldBridgeSystem::FieldKind::String:
                        components+=(value.value.stringValue
                            ?MatchRecorder::JsonString(value.value.stringValue->str()):"null");break;
                }
            }
            components+="}}";
        }
        if(firstComponent)continue;
        if(!firstEntity)json+=',';
        firstEntity=false;
        json+="{\"id\":"+std::to_string(Engine::Match::Id(entity))+",\"components\":["+components+"]}";
        if(json.size()>4u*1024u*1024u)return false;
    }
    json+="]}";
    return json.size()<=5u*1024u*1024u;
}
inline void OnSettled(Obj* model){
    // Never serialize entire probe models or perform file I/O in simulation.
    // Functional records preserve each mutation; the optional state snapshot
    // is coalesced to the owning frontend's next tick.
    if(reinterpret_cast<std::uintptr_t>(model)==Core::SceneViewContext::ModelIdentity())historyDirty=true;
}
// Record the opposite side's legal plays from the same frontend projection.
// Never alter PlayCache or query prediction/AI models. The pooled list is
// borrowed only for this call, then returned to its owning GameFacade.
inline void CaptureOpponentPlayability(Obj* game,int owner){
    namespace Hand=Engine::HandPlayability;
    std::vector<int> playable;
    if(owner<0)return;
    static auto model=BNM::Class("PvZCards.Core.Utilities","GameModel");
    static auto deciderField=model.GetField("<GameFacadeDecider>k__BackingField").cast<Obj*>();
    static auto facadeType=BNM::Class("PvZCards.Core.Utilities","GameFacade");
    static auto projection=facadeType.GetField("<EntityModel>k__BackingField").cast<Obj*>();
    static auto phase=facadeType.GetMethod("IsPlayCardPhase",0).cast<bool>();
    static auto turn=facadeType.GetMethod("IsPlayerTurn",1).cast<bool>();
    static auto plays=facadeType.GetMethod("GetValidPlays",1).cast<Obj*>();
    static auto release=facadeType.GetMethod("Return",1).cast<void>();
    static auto playType=BNM::Class("PvZCards.Engine.Dtos","Play");
    static auto type=playType.GetField("Type").cast<int>(),card=playType.GetField("CardId").cast<int>(),player=playType.GetField("PlayerId").cast<int>();
    Obj* facade=nullptr;Obj* result=nullptr;bool known=false;
    auto error=BNM::TryInvoke([&]{
        if(!deciderField.IsValid()||!projection.IsValid()||!phase.IsValid()||!turn.IsValid()||!plays.IsValid()||!release.IsValid()||!type.IsValid()||!card.IsValid()||!player.IsValid())return;
        auto* decider=deciderField[game].Get();if(!decider)return;
        auto get=BNM::Class(decider->klass).GetMethod("GetGameFacade",0).cast<Obj*>();if(!get.IsValid())return;
        facade=get[decider]();
        auto matches=[&](Obj* candidate){if(!candidate)return false;auto* model=projection[candidate].Get();return model&&(Engine::FrontendServices::IsPresentationModel(model)||reinterpret_cast<std::uintptr_t>(model)==Core::SceneViewContext::ModelIdentity());};
        if(!matches(facade)){
            auto local=BNM::Class(decider->klass).GetField("<LocalGameFacade>k__BackingField").cast<Obj*>();
            auto* authoritative=local.IsValid()?local[decider].Get():nullptr;
            if(!matches(authoritative))return;facade=authoritative;
        }
        // The current card-play phase IS a blocking effect. Rejecting all
        // blocking effects makes valid opponent plays impossible to capture.
        if(!phase[facade]()||!turn[facade](owner)){known=true;return;}
        struct Restore{Obj* previous=Hand::cacheGame;~Restore(){Hand::cacheGame=previous;}}restore;
        Hand::cacheGame=game;
        result=plays[facade](owner);if(!result)return;
        auto* list=reinterpret_cast<BNM::Structures::Mono::List<Obj*>*>(result);
        if(list->size<0||list->size>4096||(list->size>0&&(!list->items||list->size>list->GetCapacity())))return;
        known=true;
        for(int i=0;i<list->size&&playable.size()<128;++i){
            auto* play=list->GetData()[i];if(!play||player[play].Get()!=owner)continue;
            const int kind=type[play].Get(),id=card[play].Get();
            if(kind==3&&id>=0&&std::find(playable.begin(),playable.end(),id)==playable.end())playable.push_back(id);
        }
    });
    if(result&&facade)BNM::TryInvoke([&]{release[facade](result);});
    if(error.IsValid()||!known)return;
    static Obj* lastGame=nullptr;static int lastOwner=-1;static std::vector<int> last;
    if(game!=lastGame||owner!=lastOwner||last!=playable){LOG_INFO("MatchRecorder/LEGALITY: opponent=%d playable=%zu",owner,playable.size());lastGame=game;lastOwner=owner;last=playable;}
    MatchRecorder::RecordHandPlayability(owner,playable);
}
inline void CaptureHandPlayabilityImpl(Obj* command){
    namespace Hand=Engine::HandPlayability;
    if(!MatchRecorder::IsRecording()||Hand::dirty)return;
    auto* game=Engine::FrontendServices::Game();
    static auto model=BNM::Class("PvZCards.Game","HighlightPlayableCardsCommand")
        .GetField("<GameModel>k__BackingField").cast<Obj*>();
    static auto playerId=BNM::Class("PvZCards.Core.Utilities","GameModel").GetField("LocalPlayerId").cast<int>();
    if(!command||!game||!model.IsValid()||model[command].Get()!=game||!playerId.IsValid())return;
    const int input=Hand::InputState();
    std::vector<int> playable;
    if(Hand::DisplayAllowed(input)){
        auto* cache=Hand::Cache();
        using IdList=BNM::Structures::Mono::List<int>;
        static auto cards=BNM::Class("PvZCards.Game","PlayCache").GetField("PlayableCards").cast<IdList*>();
        auto* list=cache&&cards.IsValid()?cards[cache].Get():nullptr;
        if(!list||list->size<0||list->size>128){MatchRecorder::RecordHandPlayability(playerId[game].Get(),{});return;}
        if(list->size>0){
            if(!list->items||list->size>list->GetCapacity()){MatchRecorder::RecordHandPlayability(playerId[game].Get(),{});return;}
            playable.assign(list->GetData(),list->GetData()+list->size);
        }
    }
    MatchRecorder::RecordHandPlayability(playerId[game].Get(),playable);
}
inline void CaptureHandPlayability(Obj* command){
    BNM::TryInvoke([&]{CaptureHandPlayabilityImpl(command);});
}
inline void CaptureOpponentTick(){
    using Clock=std::chrono::steady_clock;static Clock::time_point next{};
    if(!MatchRecorder::IsRecording()||Clock::now()<next)return;
    next=Clock::now()+std::chrono::milliseconds(75);
    BNM::TryInvoke([&]{auto* game=Engine::FrontendServices::Game();if(!game)return;
        static auto opponent=BNM::Class("PvZCards.Core.Utilities","GameModel").GetField("OpponentPlayerId").cast<int>();
        if(opponent.IsValid())CaptureOpponentPlayability(game,opponent[game].Get());});
}
inline bool Register(){
    return ReplayVisualProvider::Register() && MatchRecorder::RegisterExtension("CustomComponents",&Capture)
        && Engine::SimulationChanges::settled.Add(&OnSettled)
        && Core::FrontendTickDispatcher::additionalPresentationTicks.Add(FlushHistory)
        && Core::FrontendTickDispatcher::additionalPresentationTicks.Add(CaptureOpponentTick)
        && Engine::HandPlayability::afterHighlight.Add(CaptureHandPlayability);
}
}

