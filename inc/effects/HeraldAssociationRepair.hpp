#pragma once
#include <atomic>
#include "core/HookRegistry.hpp"
#include "core/MetadataBinding.hpp"
#include "core/Performance.hpp"
#include "engine/EntityAccess.hpp"
#include "engine/MatchAccess.hpp"
#include "effects/HeraldAssociationPolicy.hpp"

namespace CustomComponents::Effects::HeraldAssociationRepair {
using Obj=Engine::EntityAccess::Obj;
using IntList=BNM::Structures::Mono::List<int>;
inline BNM::Field<Obj*> sourceModelField;
inline BNM::Field<IntList*> associationIds;
inline BNM::Field<int> ownerField;
inline void (*originalCopy)(Obj*,Obj*,Obj*,int,Obj*,Obj*,const void*)=nullptr;

inline IntList* Ids(Obj* association) {
    return association && associationIds.IsValid() ? Core::Metadata::Bind(associationIds,association).Get() : nullptr;
}
inline int Owner(Obj* effect) {
    auto* component=Engine::EntityAccess::Component(effect,"EffectEntity");
    return component && ownerField.IsValid() ? Core::Metadata::Bind(ownerField,component).Get() : -1;
}
inline bool BelongsTo(Obj* model,int id,int owner) {
    auto* effect=Engine::EntityAccess::Find(model,id);
    return effect && owner>=0 && Owner(effect)==owner;
}
inline void Repair(Obj* sourceModel,Obj* source,Obj* target,int cardId,Obj* destination) {
    if(!sourceModel || !destination || !source || !target || source==target || cardId<0)return;
    auto* oldIds=Ids(source);
    auto* liveIds=Ids(target);
    if(!Engine::EntityAccess::Valid(oldIds) || !Engine::EntityAccess::Valid(liveIds) || oldIds->size!=liveIds->size)return;
    // Only the CardCopier path interprets the source herald IDs as positions.
    // Do not apply this conversion to already-live state or AI deep copies.
    const std::span<const int> completed(liveIds->items->m_Items,liveIds->size);
    for(int row=0;row<oldIds->size;++row) {
        auto* oldEffect=Engine::EntityAccess::Find(sourceModel,oldIds->items->m_Items[row]);
        auto* authored=Ids(Engine::EntityAccess::Component(oldEffect,"HeraldEntities"));
        if(!Engine::EntityAccess::Valid(authored) || !authored->size)continue;
        auto* copiedEffect=Engine::EntityAccess::Find(destination,completed[row]);
        auto* copied=Ids(Engine::EntityAccess::Component(copiedEffect,"HeraldEntities"));
        if(!Engine::EntityAccess::Valid(copied) || copied==authored || copied->size!=authored->size || Owner(copiedEffect)!=cardId)continue;
        const auto desired=HeraldAssociationPolicy::Resolve({authored->items->m_Items,static_cast<std::size_t>(authored->size)},completed);
        if(!desired)continue;
        bool valid=true;
        for(int id:*desired)if(!BelongsTo(destination,id,cardId)){valid=false;break;}
        if(!valid)continue;
        auto set=BNM::Class(copied).GetMethod("set_Item",2).cast<void>();
        if(!set.IsValid())continue;
        for(int i=0;i<copied->size;++i) {
            const int previous=copied->items->m_Items[i];
            const int resolved=(*desired)[i];
            if(previous==resolved)continue;
            Core::Metadata::Bind(set,copied)(i,resolved);
            static std::atomic<unsigned> traces{0};
            if(!Core::Performance::aiDepth && traces.fetch_add(1,std::memory_order_relaxed)<128)
                LOG_INFO("CustomComponents/HeraldAssociation/REMAP: card=%d effect=%d slot=%d previous=%d resolved=%d",cardId,completed[row],i,previous,resolved);
        }
    }
}
inline void Copy(Obj* self,Obj* source,Obj* target,int cardId,Obj* destination,Obj* instances,const void* method) {
    originalCopy(self,source,target,cardId,destination,instances,method);
    // Native AssociateHeralds runs inside the per-row copy loop. Forward
    // references encounter destination slots that still contain template IDs.
    // Rebuild those links only after all destination IDs have been assigned.
    Repair(self?Core::Metadata::Bind(sourceModelField,self).Get():nullptr,source,target,cardId,destination);
}
inline bool Initialize() {
    const auto copier=BNM::Class("PvZCards.Core.Utilities","CardCopier");
    sourceModelField=copier.GetField("Model").cast<Obj*>();
    associationIds=BNM::Class("PvZCards.Engine.Components","EntityAssociation").GetField("EntityIds").cast<IntList*>();
    ownerField=BNM::Class("PvZCards.Engine.Components","EffectEntity").GetField("SourceId").cast<int>();
    auto copy=copier.GetMethod("CopyEffectEntities",{"source","target","cardEntityId","destinationModel","instances"});
    const bool ready=sourceModelField.IsValid() && associationIds.IsValid() && ownerField.IsValid() && Core::Hooks::Install(copy,Copy,originalCopy);
    LOG_INFO("CustomComponents/HeraldAssociation: ready=%d",int(ready));
    return ready;
}
}
