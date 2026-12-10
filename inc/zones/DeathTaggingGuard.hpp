#pragma once
#include <unordered_set>
#include "engine/EntityAccess.hpp"
#include "engine/MatchAccess.hpp"
#include "core/Performance.hpp"
#include "core/HookRegistry.hpp"
namespace CustomComponents::Zones::DeathTaggingGuard {
using Obj=Engine::EntityAccess::Obj;
inline void(*originalTag)(Obj*,Obj*,Obj*,const void*)=nullptr;
static void Tag(Obj* system,Obj* effect,Obj* candidates,const void* method){
    // CardDeathSystem.ProcessEffect passes the fresh List<Entity> returned by
    // its EntityFinder (verified native callsite 0x21FE28C). Other enumerable
    // implementations must not be cast to the List layout.
    if(!candidates || !candidates->klass || std::string_view(candidates->klass->name)!="List`1"){
        originalTag(system,effect,candidates,method);return;
    }
    auto* list=reinterpret_cast<Engine::EntityAccess::List*>(candidates);
    if(!Engine::EntityAccess::Valid(list)){originalTag(system,effect,candidates,method);return;}
    auto remove=BNM::Class(candidates).GetMethod("RemoveAt",1).cast<void>();
    if(!remove.IsValid()){originalTag(system,effect,candidates,method);return;}
    std::unordered_set<int> seen;
    std::vector<int> excluded;
    for(int i=0;i<list->size;++i){
        auto* card=list->items->m_Items[i];
        if(!card || Engine::EntityAccess::Component(card,"Dead") || !seen.insert(Engine::Match::Id(card)).second)excluded.push_back(i);
    }
    for(auto it=excluded.rbegin();it!=excluded.rend();++it)Core::Metadata::Bind(remove,candidates)(*it);
    if(!excluded.empty() && !Core::Performance::aiDepth)LOG_INFO("CustomComponents/DeathTaggingGuard: skipped=%d remaining=%d",int(excluded.size()),list->size);
    if(list->size)originalTag(system,effect,candidates,method);
}
inline bool Initialize(){return Core::Hooks::Install(BNM::Class("PvZCards.Core.Systems","CardDeathSystem").GetMethod("TagCardsForDiscard",2),Tag,originalTag);}
}
