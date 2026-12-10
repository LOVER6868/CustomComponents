#pragma once
#include <atomic>
#include <optional>
#include <BNM/Class.hpp>
#include <BNM/BasicMonoStructures.hpp>
#include <BNM/Exceptions.hpp>
#include "core/MetadataBinding.hpp"
#include <BNM/Method.hpp>
#include <BNM/Field.hpp>
#include "core/HookRegistry.hpp"
#include "core/Performance.hpp"

namespace CustomComponents::Engine::AiPerformance {
using Obj = BNM::IL2CPP::Il2CppObject;
inline void (*originalUpdate)(Obj*, const void*) = nullptr;
inline void (*originalEndTurn)(Obj*,Obj*,const void*)=nullptr;
inline void EndTurn(Obj* service,Obj* play,const void* method){
    Core::Performance::Scope timing(Core::Performance::Area::TurnPass,"local-end-turn");
    originalEndTurn(service,play,method);
}
inline void (*originalSelectTarget)(Obj*,const void*)=nullptr;
inline void (*originalSimulateUpdate)(Obj*,const void*)=nullptr;
inline void (*originalCopyGameState)(Obj*,Obj*,const void*)=nullptr;
inline void CopyGameState(Obj* copier,Obj* injector,const void* method){
    const bool ai=Core::Performance::aiDepth!=0;
    std::optional<Core::Performance::Scope> timing;
    if(ai)timing.emplace(Core::Performance::Area::AiModelCopy,"AI-GameStateCopier.CopyGameStateTo");
    originalCopyGameState(copier,injector,method);
}
inline void SimulateUpdate(Obj* executor,const void* method){
    Core::Performance::AiScope ai;
    Core::Performance::Scope timing(Core::Performance::Area::AiCandidateStep,"stock-simulate-step");
    originalSimulateUpdate(executor,method);
}
inline void SelectTarget(Obj* executor,const void* method){
    Core::Performance::AiScope ai;
    Core::Performance::Scope timing(Core::Performance::Area::AiCandidateStep,"select-target");
    if(!Core::Performance::enabled){originalSelectTarget(executor,method);return;}
    // AiActionDescriptor is declared on the closed generic parent
    // AiActionExecutor<AiSelectTargetActionDescriptor>, not on this subclass.
    static auto descriptor=[] {
        auto executor=BNM::Class("PvZCards.Core.AI.AiActions","AiSelectTargetActionExecutor");
        return executor.GetParent().GetField("AiActionDescriptor").cast<Obj*>();
    }();
    static auto target=BNM::Class("PvZCards.Core.AI.AiActions","AiSelectTargetActionDescriptor").GetField("TargetId").cast<int>();
    static auto player=BNM::Class("PvZCards.Core.AI.AiActions","AiSelectTargetActionDescriptor").GetField("PlayerId").cast<int>();
    Obj* selection=executor && descriptor.IsValid()?descriptor[executor].Get():nullptr;
    const int selectedTarget=selection && target.IsValid()?target[selection].Get():-1;
    const int owner=selection && player.IsValid()?player[selection].Get():-1;
    static std::atomic<unsigned> samples{0};
    if(samples.fetch_add(1)<128)LOG_INFO("CustomComponents/AI/PF3_TARGET: phase=SELECT_BEGIN executor=%p descriptor=%p player=%d target=%d stockSelection=1 hiddenCardData=none",
        executor,selection,owner,selectedTarget);
    originalSelectTarget(executor,method);
    if(samples.load()<128)LOG_INFO("CustomComponents/AI/PF3_TARGET: phase=SELECT_RETURN executor=%p player=%d target=%d nativeResult=async-or-stock",
        executor,owner,selectedTarget);
}

inline void Update(Obj* executor, const void* method) {
    // No sampling: three-second Performance reports contain aggregate call
    // count, total, maximum and exclusive time, including idle polling.
    // The Scope is inert unless the opt-in Performance setting is enabled.
    Core::Performance::AiScope ai;
    Core::Performance::Scope timing(Core::Performance::Area::AiScorerPoll,"scorer-poll-all");
    originalUpdate(executor, method);
}

inline int deepCandidateLimit=0;
inline BNM::Field<Obj*> rankedActions;
inline BNM::Class endTurnDescriptor;
inline void (*originalRankedActions)(Obj*,Obj*,const void*)=nullptr;

static void LimitRankedActions(Obj* executor,Obj* descriptor,const void* method) {
    originalRankedActions(executor,descriptor,method);
    if(!descriptor || deepCandidateLimit==0)return;
    Obj* actions=Core::Metadata::Bind(rankedActions,descriptor).Get();
    auto* list=reinterpret_cast<BNM::Structures::Mono::List<Obj*>*>(actions);
    if(!list || !list->items || list->size<=deepCandidateLimit ||
       static_cast<std::size_t>(list->size)>list->items->capacity)return;

    // Stock builds this scratch list from the shallow scores. The full
    // candidate list remains on the base descriptor and owns their lifetime.
    const int total=list->size;
    int pass=-1;
    for(int index=0;index<total;++index){
        Obj* action=list->items->m_Items[index];
        if(action && BNM::IsA(action,endTurnDescriptor)){pass=index;break;}
    }
    static auto set=BNM::Class(actions).GetMethod("set_Item",2).cast<void>();
    static auto remove=BNM::Class(actions).GetMethod("RemoveRange",2).cast<void>();
    if(!remove.IsValid() || (pass>=deepCandidateLimit && !set.IsValid()))return;
    const bool reservePass=pass>=deepCandidateLimit;
    Obj* last=list->items->m_Items[deepCandidateLimit-1];
    auto failure=BNM::TryInvoke([&]{
        if(reservePass)Core::Metadata::Bind(set,actions)(deepCandidateLimit-1,list->items->m_Items[pass]);
        Core::Metadata::Bind(remove,actions)(deepCandidateLimit,total-deepCandidateLimit);
    });
    if(failure.IsValid()){
        if(reservePass && list->size==total)
            BNM::TryInvoke([&]{Core::Metadata::Bind(set,actions)(deepCandidateLimit-1,last);});
        LOG_WARN("CustomComponents/AI/DEEP_PASS: candidate list update failed");
        return;
    }
    if(Core::Performance::enabled)
        LOG_INFO("CustomComponents/AI/DEEP_PASS: ranked=%d retained=%d endTurnKept=%d reservedSlot=%d",
            total,list->size,int(pass>=0),int(reservePass));
}

inline bool InitializeDeepPass(int limit) {
    deepCandidateLimit=limit>0?std::max(2,limit):0;
    if(!deepCandidateLimit)return true;
    const char* aiNamespace="PvZCards.Core.AI.AiActions";
    rankedActions=BNM::Class(aiNamespace,"AiScoreActionsAndStoreBestInContextDescriptor")
        .GetField("ActionsToSimulate").cast<Obj*>();
    endTurnDescriptor=BNM::Class(aiNamespace,"AiEndTurnActionDescriptor");
    return rankedActions.IsValid() && endTurnDescriptor.IsValid() &&
        Core::Hooks::Install(BNM::Class(aiNamespace,"AiTwoPhaseSimulateAndScoreActionExecutor")
            .GetMethod("FillDescriptorWithActionsSortedByFirstPassScore",1),LimitRankedActions,originalRankedActions);
}

inline bool Initialize() {
    auto executor = BNM::Class("PvZCards.Core.AI.AiActions", "AiSimulateAndScoreActionExecutor");
    const bool scorer=Core::Hooks::Install(executor.GetMethod("OnUpdate",0),Update,originalUpdate);
    const bool target=Core::Hooks::Install(BNM::Class("PvZCards.Core.AI.AiActions","AiSelectTargetActionExecutor").GetMethod("SelectTarget",0),SelectTarget,originalSelectTarget);
    const bool simulation=Core::Hooks::Install(BNM::Class("PvZCards.Core.AI.AiActions","AiSimulateActionExecutor").GetMethod("OnUpdate",0),SimulateUpdate,originalSimulateUpdate);
    const bool copy=Core::Hooks::Install(BNM::Class("PvZCards.Core.Utilities","GameStateCopier").GetMethod("CopyGameStateTo",1),CopyGameState,originalCopyGameState);
    LOG_INFO("CustomComponents/AI/PROFILE_INIT: scorer=%d target=%d simulate=%d copy=%d",int(scorer),int(target),int(simulation),int(copy));
    const bool endTurn=Core::Hooks::Install(BNM::Class("PvZCards.Core.Services","LocalEndTurnService")
        .GetMethod("Process",1),EndTurn,originalEndTurn);
    return scorer && target && simulation && copy && endTurn;
}
}
