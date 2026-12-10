#pragma once
#include "core/Observers.hpp"
#include "core/HookRegistry.hpp"
#include "engine/MatchAccess.hpp"
#include "core/ModelRegistry.hpp"
#include "core/MetadataBinding.hpp"
#include "core/Performance.hpp"
#include <map>
#include <mutex>
#include <optional>
namespace CustomComponents::Engine::ZoneChanges {
using Obj=BNM::IL2CPP::Il2CppObject;
inline Core::Observers<Obj*,int> beforeLaneRemove,afterLaneRemove,afterDiscardAdd,beforeHandAdd,beforeHandRemove;
inline void(*originalLane)(Obj*,int,const void*)=nullptr;
inline void(*originalDiscard)(Obj*,int,int,const void*)=nullptr;
inline void(*originalHand)(Obj*,Obj*,Obj*,const void*)=nullptr;
inline void(*originalHandRemove)(Obj*,Obj*,Obj*,const void*)=nullptr;
inline Obj* Model(Obj* self){auto field=BNM::Class(self).GetField("<Entities>k__BackingField").cast<Obj*>();return field.IsValid()?field[self].Get():nullptr;}
// Numeric identities only; never keep a managed entity pointer past removal.
inline std::mutex formerLaneMutex;
inline std::map<std::pair<Core::ModelRegistry::Token,int>,int> formerLanes;
inline void RememberFormerLane(Obj* model,int card,int lane){
    if(!model || card<0 || !EntityAccess::Component(EntityAccess::Find(model,lane),"Lane"))return;
    auto token=Core::ModelRegistry::Identify(model,true);if(!token)return;
    {std::lock_guard<std::mutex> lock(formerLaneMutex);formerLanes[{token,card}]=lane;}
}
inline void CaptureFormerLane(Obj* model,int card){
    auto* entity=EntityAccess::Find(model,card);
    auto* position=EntityAccess::Component(entity,"LaneElement");
    static auto ids=BNM::Class("PvZCards.Engine.Components","LaneElement").GetField("LaneIds").cast<BNM::Structures::Mono::List<int>*>();
    auto* list=position && ids.IsValid()?Core::Metadata::Bind(ids,position).Get():nullptr;
    if(!EntityAccess::Valid(list) || list->size!=1)return;
    int lane=list->items->m_Items[0];
    if(!EntityAccess::Component(EntityAccess::Find(model,lane),"Lane"))return;
    RememberFormerLane(model,card,lane);
    if(!Core::Performance::aiDepth)LOG_INFO("CustomComponents/FormerLane/CAPTURE: card=%d lane=%d",card,lane);
}
inline void RetireFormerLanes(Core::ModelRegistry::Token token){
    std::lock_guard<std::mutex> lock(formerLaneMutex);
    std::erase_if(formerLanes,[&](const auto& row){return row.first.first==token;});
}
inline std::optional<int> FormerLane(Obj* model,int card){
    if(!model || card<0)return {};
    auto token=Core::ModelRegistry::Identify(model);
    {std::lock_guard<std::mutex> lock(formerLaneMutex);
     auto it=formerLanes.find({token,card});if(it!=formerLanes.end())return it->second;}
    auto* last=EntityAccess::Component(EntityAccess::Find(model,card),"LastLane");
    static auto field=BNM::Class("PvZCards.Engine.Components","LastLane").GetField("LaneId").cast<int>();
    if(!last || !field.IsValid())return {};
    int lane=Core::Metadata::Bind(field,last).Get();return EntityAccess::Component(EntityAccess::Find(model,lane),"Lane")?std::optional<int>(lane):std::nullopt;
}
static void Lane(Obj* self,int card,const void* method){Obj* model=Model(self);CaptureFormerLane(model,card);beforeLaneRemove.Notify(model,card);originalLane(self,card,method);afterLaneRemove.Notify(model,card);}
static void Discard(Obj* self,int card,int pile,const void* method){Obj* model=Model(self);originalDiscard(self,card,pile,method);afterDiscardAdd.Notify(model,card);}
static void Hand(Obj* self,Obj* hand,Obj* card,const void* method){beforeHandAdd.Notify(Model(self),Match::Id(card));originalHand(self,hand,card,method);}
static void HandRemove(Obj* self,Obj* hand,Obj* card,const void* method){beforeHandRemove.Notify(Model(self),Match::Id(card));originalHandRemove(self,hand,card,method);}
inline bool Initialize(){return Core::ModelRegistry::retired.Add(RetireFormerLanes) && Core::Hooks::Install(BNM::Class("PvZCards.Core.Systems.Utilities","HandModifier").GetMethod("RemoveCard",2),HandRemove,originalHandRemove) && Core::Hooks::Install(BNM::Class("PvZCards.Core.Systems.Utilities","LaneModifier").GetMethod("RemoveCardFromLane",1),Lane,originalLane) && Core::Hooks::Install(BNM::Class("PvZCards.Core.Systems.Utilities","DiscardPileModifier").GetMethod("AddCard",2),Discard,originalDiscard) && Core::Hooks::Install(BNM::Class("PvZCards.Core.Systems.Utilities","HandModifier").GetMethod("AddCard",2),Hand,originalHand);}
}
