#pragma once
#include <atomic>
#include <cstdint>
#include <optional>
#include <BNM/Class.hpp>
#include <BNM/Method.hpp>
#include "core/MetadataBinding.hpp"
#include "core/Performance.hpp"
#include "core/HookRegistry.hpp"
#include "engine/EntityAccess.hpp"
#include "engine/MatchAccess.hpp"
#include "log.h"

namespace CustomComponents::CostAudit {
using Obj=Engine::EntityAccess::Obj;
using List=Engine::EntityAccess::List;
struct Snapshot { int base=0, total=0, modifiers=0; bool valid=false,free=false; };
inline bool Sample(std::atomic<unsigned>& count,unsigned limit){
    if(Core::Performance::aiDepth || count.load(std::memory_order_relaxed)>=limit)return false;
    return count.fetch_add(1,std::memory_order_relaxed)<limit;
}
inline Snapshot Read(Obj* card){
    Snapshot result;
    auto* cost=Engine::EntityAccess::Component(card,"SunCost");
    static const auto value=BNM::Class("PvZCards.Engine.Components","SunCost").GetField("SunCostValue").cast<Obj*>();
    static const auto base=BNM::Class("PvZCards.Engine.Components.Data","ModifiableInt").GetField("BaseValue").cast<int>();
    static const auto modifiers=BNM::Class("PvZCards.Engine.Components.Data","ModifiableInt").GetField("Modifiers").cast<List*>();
    static const auto calculate=BNM::Class("PvZCards.Engine.Utilities","ModifiableIntCalculator").GetMethod("CalculateValue",1).cast<int>();
    if(!cost || !value.IsValid() || !base.IsValid() || !modifiers.IsValid() || !calculate.IsValid())return result;
    auto* amount=Core::Metadata::Bind(value,cost).Get();if(!amount)return result;
    auto* list=Core::Metadata::Bind(modifiers,amount).Get();if(!Engine::EntityAccess::Valid(list))return result;
    auto calc=calculate;
    result={Core::Metadata::Bind(base,amount).Get(),calc(amount),list->size,true,Engine::EntityAccess::Component(card,"FreeSunCost")!=nullptr};
    return result;
}
inline int Guid(Obj* card){
    static const auto field=BNM::Class("PvZCards.Engine.Components","Card").GetField("Guid").cast<int>();
    auto* component=Engine::EntityAccess::Component(card,"Card");return component && field.IsValid()?Core::Metadata::Bind(field,component).Get():-1;
}
inline void Transition(const char* operation,Obj* card,int effect,int requested,const Snapshot& before,const Snapshot& after){
    if(!before.valid || !after.valid)return;
    LOG_INFO("CustomComponents/Cost/%s: card=%d guid=%d effect=%d requested=%d base=%d raw=%d->%d modifiers=%d->%d free=%d->%d",
        operation,Engine::Match::Id(card),Guid(card),effect,requested,before.base,before.total,after.total,before.modifiers,after.modifiers,int(before.free),int(after.free));
}
inline std::atomic<unsigned> applications{0},removals{0},payments{0};
inline void(*originalRemove)(Obj*,Obj*,Obj*,const void*)=nullptr;
inline void Remove(Obj* self,Obj* card,Obj* matcher,const void* method){
    const bool trace=Sample(removals,192);const auto before=trace?Read(card):Snapshot{};
    originalRemove(self,card,matcher,method);
    if(trace){const auto after=Read(card);if(before.total!=after.total || before.modifiers!=after.modifiers)Transition("REMOVE",card,-1,0,before,after);}
}
inline std::optional<int> Used(Obj* player){
    static const auto field=BNM::Class("PvZCards.Engine.Components","SunCounter").GetField("AmountUsed").cast<int>();
    auto* counter=Engine::EntityAccess::Component(player,"SunCounter");
    return counter && field.IsValid()?std::optional<int>(Core::Metadata::Bind(field,counter).Get()):std::nullopt;
}
inline void(*originalPay)(Obj*,Obj*,Obj*,int,const void*)=nullptr;
inline void Pay(Obj* self,Obj* player,Obj* card,int location,const void* method){
    const bool trace=Sample(payments,96);const auto before=trace?Read(card):Snapshot{};const auto used=trace?Used(player):std::nullopt;
    originalPay(self,player,card,location,method);
    if(trace && before.valid && used){if(auto after=Used(player))LOG_INFO("CustomComponents/Cost/PAY: card=%d guid=%d player=%d base=%d raw=%d free=%d paid=%lld used=%d->%d",
        Engine::Match::Id(card),Guid(card),Engine::Match::Id(player),before.base,before.total,int(before.free),static_cast<long long>(std::int64_t(*after)-*used),*used,*after);}
}
inline void Initialize(){
    const bool remove=Core::Hooks::Install(BNM::Class("PvZCards.Core.Systems","SunCostBuffRemover").GetMethod("RemoveBuffsAndRecordInHistory",2),Remove,originalRemove);
    const bool pay=Core::Hooks::Install(BNM::Class("PvZCards.Core.Systems","DeductSunCostOnPlaySystem").GetMethod("DeductSunCost",3),Pay,originalPay);
    LOG_INFO("CustomComponents/Cost/AUDIT: removal=%d payment=%d",int(remove),int(pay));
}
}
