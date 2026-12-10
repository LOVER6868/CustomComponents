#pragma once
#include <array>
#include <optional>
#include <vector>
#include "engine/EffectGuards.hpp"
#include "engine/CardStatValues.hpp"
#include "engine/TriggerDispatch.hpp"

namespace CustomComponents::Variables::PreResetStats {
using Obj=Engine::EntityAccess::Obj;
using Stat=Engine::CardStatValues::Stat;
// Only numeric values and model/event identities are retained. Scope is the
// native effect router invocation, not the lifetime of a card or a match.
struct Frame {
    Core::ModelRegistry::Token model=0;
    unsigned long long serial=0;
    int target=-1;
    std::array<std::optional<int>,9> values{};
};
inline thread_local std::vector<Frame> frames;
inline thread_local const Engine::TriggerDispatch::Context* earlyEvent=nullptr;
struct Scope {
    const Engine::TriggerDispatch::Context* previous;
    explicit Scope(const Engine::TriggerDispatch::Context& event):previous(earlyEvent){earlyEvent=&event;}
    ~Scope(){earlyEvent=previous;}
};
inline void Before(const Engine::EffectGuards::Context& event){
    auto* effect=event.effect;
    if(!effect || !effect->klass || std::string_view(effect->klass->name)!="ReturnToHandFromPlayEffect")return;
    auto token=Engine::RouterContext::RouterModel(event.router);
    auto* model=Core::ModelRegistry::Get(token);
    static auto target=BNM::Class("PvZCards.Engine","Effect").GetField("TargetId").cast<int>();
    if(!model || !target.IsValid())return;
    const int id=target[effect].Get();
    auto* card=Engine::EntityAccess::Find(model,id);
    if(!Engine::EntityAccess::Component(card,"LaneElement"))return;
    Frame frame{token,event.event,id,{}};
    for(int i=0;i<int(frame.values.size());++i)
        frame.values[i]=Engine::CardStatValues::Read(card,static_cast<Stat>(i));
    frames.push_back(frame);
}
inline void After(const Engine::EffectGuards::Context& event){
    std::erase_if(frames,[&](const auto& frame){return frame.serial==event.event;});
}
// Outer optional means this is a read of the bounced event target. Inner
// optional is absent for an unavailable stat; never substitute reset stats.
inline std::optional<std::optional<int>> Read(Obj* model,Obj* owner,std::string_view name){
    if(!earlyEvent || earlyEvent->event!="ReturnToHandTrigger" || earlyEvent->model!=model || !owner || !earlyEvent->effect)return {};
    const auto stat=Engine::CardStatValues::Parse(name);
    if(stat==Stat::Invalid)return {};
    static auto target=BNM::Class("PvZCards.Engine","Effect").GetField("TargetId").cast<int>();
    if(!target.IsValid() || target[earlyEvent->effect].Get()!=Engine::Match::Id(owner))return {};
    const auto token=Core::ModelRegistry::Identify(model,false);
    for(auto it=frames.rbegin();it!=frames.rend();++it){
        if(it->model==token && it->serial==earlyEvent->serial && it->target==Engine::Match::Id(owner))
            return std::optional<std::optional<int>>(std::in_place,it->values[static_cast<int>(stat)]);
    }
    return std::optional<std::optional<int>>(std::in_place,std::nullopt);
}
inline bool Initialize(){return Engine::EffectGuards::before.Add(Before) && Engine::EffectGuards::after.Add(After);}
}
