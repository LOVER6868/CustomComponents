#include "engine/EffectDurations.hpp"
#include "engine/GrantPreparation.hpp"
#include "effects/RemoveGrantAbilityEffectDescriptor.hpp"
#include "abilities/WitheringSystem.hpp"
#include "core/HookRegistry.hpp"
#include "core/MetadataBinding.hpp"
#pragma once
#include "abilities/GrantHistory.hpp"
#include "diagnostics/DiagnosticLogging.hpp"
#include "core/Performance.hpp"
#include "core/AbilityRegistry.hpp"
#include "abilities/RandomKeywordSystem.hpp"
#include "abilities/AbilityDefinitions.hpp"
#include "abilities/GrantAbilityPresentation.hpp"
#include "abilities/GrantAbilitySerialization.hpp"
#include "abilities/GrantableAbilityRuntime.hpp"
#include "presentation/ZoneTriggeredAbilityPresentationSystem.hpp"
namespace CustomComponents::GrantAbility {
    // Ability-specific storage, names and visuals are registered before this
    // system starts. This file owns only the generic grant/remove lifecycle.
    using ProcessFn = void (*)(void*, void*, const void*);
    inline ProcessFn originalGrant = nullptr, originalRemove = nullptr, originalTurnEnd = nullptr;
    using AttemptFn = void (*)(void*, const void*);
    inline AttemptFn originalNextFighter = nullptr;

    inline BNM::Field<int> sourceId, targetId, grantType, grantDuration, removeType, removeDuration;
    inline BNM::Field<void*> grantModel, grantHistory, removeModel, removeRemover, turnFinder, turnRemover, nextFinder, nextRemover, finderModel;
    inline BNM::Field<void*> removerHistory;
    inline BNM::Method<void*> entityById, allEntities;
    inline BNM::Method<int> entityId;
    inline BNM::Method<int> abilityValue;
    inline BNM::Method<void*> historyAddRecord;
    inline BNM::Method<void> recordSetDefaults, recordSetAbilityType, recordSetAbilityValue;
    inline BNM::MonoType* abilityGrantedRecordType = nullptr;
    inline BNM::MonoType* abilityRemovedRecordType = nullptr;
    inline BNM::Method<void> removedRecordSetTargetId, removedRecordSetAbilityType;

    static void GrantHookImpl(void* self, void* effect, const void* method) {
        auto* adapter = effect ? AbilityRegistry::Find(Core::Metadata::Bind(grantType,effect).Get()) : nullptr;
        if (!adapter) { originalGrant(self, effect, method); return; }
        auto* model = Core::Metadata::Bind(grantModel,self).Get();
        auto* target = model ? Core::Metadata::Bind(entityById,model)(Core::Metadata::Bind(targetId,effect).Get()) : nullptr;
        const int duration = Core::Metadata::Bind(grantDuration,effect).Get();
        if (!Engine::EffectDurations::Known(duration)) {
            LOG_ERR("CustomComponents/GrantAbility: unsupported duration %d", duration); return;
        }
        const auto historyBefore=Abilities::GrantHistory::Capture(static_cast<BNM::IL2CPP::Il2CppObject*>(target),*adapter);
        bool applied = false;
        const int source = Core::Metadata::Bind(sourceId,effect).Get();
        const int value = Core::Metadata::Bind(abilityValue,effect)();
        const auto operation = GrantAbilitySerialization::Get(
            GrantAbilitySerialization::effects, effect);
        if (target) {
            if (adapter->storage == AbilityStorage::Numeric) {
                applied = NumericAbility::Apply(
                    target, adapter->numericValue(target, true), adapter->id,
                    source, duration, value, operation);
            } else if(adapter->storage==AbilityStorage::Marker) {
                auto* component=adapter->component(target,true);
                if(component){auto remove=GrantableAbilityRuntime::removeCounter;auto add=GrantableAbilityRuntime::addCounter;remove[component](duration,source);add[component](duration,source,0);applied=true;}
            } else if(adapter->id==Abilities::Withering::Id) {
                applied=Abilities::Withering::Apply(static_cast<BNM::IL2CPP::Il2CppObject*>(adapter->component(target,true)),duration,source,value);
            } else if(adapter->id==Abilities::LaneAttacks::AlsoId || adapter->id==Abilities::LaneAttacks::OnlyId) {
                applied=Abilities::LaneAttacks::Grant(static_cast<BNM::IL2CPP::Il2CppObject*>(adapter->component(target,true)),duration,source,value,operation==NumericAbility::Operation::Set);
            } else {
                applied = GrantableAbilityRuntime::Apply(
                    adapter->component(target, true), duration, source, value, operation);
            }
        }
        if(applied && !Core::Performance::aiDepth)Systems::ZoneTriggeredAbilityPresentationSystem::frameStatsDirty=true;
        if(applied && adapter->storage==AbilityStorage::Marker)
            Abilities::MarkerGrants::Sync(static_cast<BNM::IL2CPP::Il2CppObject*>(target),static_cast<BNM::IL2CPP::Il2CppObject*>(adapter->component(target,false)),adapter->name);
        if (!applied) {
            LOG_ERR("CustomComponents/GrantAbility: failed to apply %s", adapter->name); return;
        }
        Abilities::GrantHistory::Changed(static_cast<BNM::IL2CPP::Il2CppObject*>(target),*adapter,historyBefore,source,duration,int(operation));
        if(adapter->id==Abilities::ChargeValues::Id && !Core::Performance::aiDepth){
            auto* amount=adapter->numericValue(target,false);
            LOG_INFO("CustomComponents/Charge/GRANT: target=%d source=%d duration=%d operation=%d requested=%d total=%d active=%d",
                Core::Metadata::Bind(targetId,effect).Get(),source,duration,int(operation),value,
                amount?NumericAbility::calculate(amount):0,int(Abilities::ChargeValues::Active(amount)));
        }
        // Stock GrantAbilitySystem also publishes an AbilityGrantedRecord into History.
        // Our custom path bypasses stock ProcessEffect, so recreate that record here.  The
        // Game-side AbilityGrantedRecordProcessor is what normally drives grant visuals.
        auto* history = Core::Metadata::Bind(grantHistory,self).Get();
        if (history && abilityGrantedRecordType && historyAddRecord.IsValid()) {
            auto* record = Core::Metadata::Bind(historyAddRecord,history)(abilityGrantedRecordType);
            if (record) {
                if (recordSetDefaults.IsValid()) Core::Metadata::Bind(recordSetDefaults,record)(effect);
                if (recordSetAbilityType.IsValid()) Core::Metadata::Bind(recordSetAbilityType,record)(adapter->id);
                if (recordSetAbilityValue.IsValid()) Core::Metadata::Bind(recordSetAbilityValue,record)(adapter->storage==AbilityStorage::Marker?0:value);
            }
            else {
                LOG_ERR("CustomComponents/GrantAbility/History: History.AddRecord(AbilityGrantedRecord) returned null");
            }
        }
        else {
            LOG_ERR("CustomComponents/GrantAbility/History: unavailable history=%p recordType=%p addRecord=%d",
                history, abilityGrantedRecordType, historyAddRecord.IsValid() ? 1 : 0);
        }

        if constexpr (CustomComponents::Diagnostics::kVerbose) CC_DIAG("CustomComponents/GrantAbility: %s value=%d duration=%d source=%d target=%d",
            adapter->name, Core::Metadata::Bind(abilityValue,effect)(), duration, Core::Metadata::Bind(sourceId,effect).Get(), Core::Metadata::Bind(targetId,effect).Get());
    }
    static void GrantHook(void* self, void* effect, const void* method) {
        if (Engine::GrantPreparation::prepare && !Engine::GrantPreparation::prepare(
                static_cast<Engine::GrantPreparation::Obj*>(Core::Metadata::Bind(grantModel,self).Get()),
                static_cast<Engine::GrantPreparation::Obj*>(effect))) return;
        Systems::ZoneTriggeredAbilityPresentationSystem::AuditOwnedEffect(2, self,
            static_cast<Systems::ZoneTriggeredAbilityPresentationSystem::Obj*>(effect),
            [&] { Abilities::RandomKeyword::Grant(self,effect,[&]{GrantHookImpl(self,effect,method);}); });
    }

    // Stock GrantableAbilityRemover::RecordAbilityRemoval creates an AbilityRemovedRecord,
    // stores TargetId (RecordKey 1) and GrantableAbilityType (RecordKey 22), then History
    // dispatches it. Custom NumericAbility removal bypasses that path, so reproduce the
    // same record shape here. This is the removal-side counterpart to AbilityGrantedRecord.
    inline void PublishAbilityRemoved(void* remover, void* entity, int abilityType) {
        auto* history = remover && removerHistory.IsValid() ? Core::Metadata::Bind(removerHistory,remover).Get() : nullptr;
        if (!history || !entity || !abilityRemovedRecordType || !historyAddRecord.IsValid() ||
            !entityId.IsValid() || !removedRecordSetTargetId.IsValid() || !removedRecordSetAbilityType.IsValid()) {
            LOG_ERR("CustomComponents/GrantAbility/RemoveHistory: unavailable remover=%p history=%p entity=%p recordType=%p",
                remover, history, entity, abilityRemovedRecordType);
            return;
        }
        auto* record = Core::Metadata::Bind(historyAddRecord,history)(abilityRemovedRecordType);
        if (!record) {
            LOG_ERR("CustomComponents/GrantAbility/RemoveHistory: History.AddRecord(AbilityRemovedRecord) returned null");
            return;
        }
        const int id = Core::Metadata::Bind(entityId,entity)();
        Core::Metadata::Bind(removedRecordSetTargetId,record)(1, id);       // RecordKey::TargetId
        Core::Metadata::Bind(removedRecordSetAbilityType,record)(22, abilityType); // RecordKey::GrantableAbilityType
    }

    inline bool RemoveCustomAbility(void* remover, void* entity, const AbilityAdapter& adapter,
        int duration, int source, bool expiry = false) {
        if (!entity) return false;
        const auto historyBefore=Abilities::GrantHistory::Capture(static_cast<BNM::IL2CPP::Il2CppObject*>(entity),adapter);

        // Snapshot Withering before expiration mutates its counters. Checking
        // Mode() only afterward misses removal of Withering itself.
        const bool witheringWasActive=Abilities::Withering::Mode(
            static_cast<BNM::IL2CPP::Il2CppObject*>(Abilities::Withering::Get(entity,false)))>0;
        bool before = false;
        bool after = false;
        if (adapter.storage == AbilityStorage::Numeric) {
            auto* value = adapter.numericValue(entity, false);
            before = value && (adapter.numericActive ? adapter.numericActive(value) : NumericAbility::calculate(value) > 0);
            NumericAbility::Remove(entity, value, adapter.id, duration, source, expiry);
            value = adapter.numericValue(entity, false);
            after = value && (adapter.numericActive ? adapter.numericActive(value) : NumericAbility::calculate(value) > 0);
            if(adapter.id==Abilities::ChargeValues::Id && !Core::Performance::aiDepth && before && historyBefore!=Abilities::GrantHistory::Capture(static_cast<BNM::IL2CPP::Il2CppObject*>(entity),adapter))
                LOG_INFO("CustomComponents/Charge/REMOVE: target=%d source=%d duration=%d expiry=%d total=%d active=%d",
                    Core::Metadata::Bind(entityId,entity)(),source,duration,int(expiry),value?NumericAbility::calculate(value):0,int(after));
        } else {
            auto* component = adapter.component(entity, false);
            before = adapter.storage==AbilityStorage::Marker ? Abilities::MarkerGrants::Active(static_cast<BNM::IL2CPP::Il2CppObject*>(component)) : GrantableAbilityRuntime::Active(component);
            GrantableAbilityRuntime::Remove(component, duration, source, expiry);
            if(adapter.storage==AbilityStorage::Marker)Abilities::MarkerGrants::Sync(static_cast<BNM::IL2CPP::Il2CppObject*>(entity),static_cast<BNM::IL2CPP::Il2CppObject*>(component),adapter.name);
            after = adapter.storage==AbilityStorage::Marker ? Abilities::MarkerGrants::Active(static_cast<BNM::IL2CPP::Il2CppObject*>(component)) : GrantableAbilityRuntime::Active(component);
        }

        Abilities::GrantHistory::Changed(static_cast<BNM::IL2CPP::Il2CppObject*>(entity),adapter,historyBefore,source,duration,-1,expiry);
        if(before!=after && !Core::Performance::aiDepth)Systems::ZoneTriggeredAbilityPresentationSystem::frameStatsDirty=true;
        if (before && !after) {
            auto* card=static_cast<BNM::IL2CPP::Il2CppObject*>(entity);
            const bool removedFromView=Engine::EntityAccess::Component(card,"DiscardPileElement") ||
                Engine::EntityAccess::Component(card,"DeckElement") ||
                (expiry && witheringWasActive);
            // A turn-end discard may be queued before this expiry record is
            // rendered. Its view will disappear first; never enqueue a stale
            // ability-removal presentation for that Withering card.
            // AbilityRemovedRecordProcessor requires AbilityGrantableTarget.
            // After Withering moved a card out of its hand/board the frontend
            // can no longer map it. The state removal is valid; its obsolete
            // presentation record is not. Do not suppress on-board records.
            if(!removedFromView)PublishAbilityRemoved(remover, entity, adapter.id);
            else {static std::atomic<unsigned> skipped{0};if(skipped.fetch_add(1)<20)
                LOG_INFO("CustomComponents/Withering/AVOID_ORPHANED_ABILITY_RECORD: card=%d ability=%d",Engine::Match::Id(card),adapter.id);}
            return true;
        }
        return false;
    }

    static void RemoveHookImpl(void* self, void* effect, const void* method) {
        auto* adapter = effect ? AbilityRegistry::Find(Core::Metadata::Bind(removeType,effect).Get()) : nullptr;
        if (!adapter) { originalRemove(self, effect, method); return; }
        auto* model = Core::Metadata::Bind(removeModel,self).Get();
        auto* target = model ? Core::Metadata::Bind(entityById,model)(Core::Metadata::Bind(targetId,effect).Get()) : nullptr;
        auto* remover = removeRemover.IsValid() ? Core::Metadata::Bind(removeRemover,self).Get() : nullptr;
        if (target) RemoveCustomAbility(remover, target, *adapter,
            Core::Metadata::Bind(removeDuration,effect).Get(), Core::Metadata::Bind(sourceId,effect).Get());
    }

    inline void RemoveCompletely(void* self,void* effect) {
        const int type=removeType[effect].Get();auto* model=removeModel[self].Get();
        auto* target=model?entityById[model](targetId[effect].Get()):nullptr;if(!target)return;
        if(type==Abilities::RandomKeyword::Id) {
            auto entries=Abilities::RandomKeyword::GivenTo(static_cast<BNM::IL2CPP::Il2CppObject*>(target));
            const int priorSource=sourceId[effect].Get();
            for(auto entry:entries){removeType[effect].Set(entry.type);removeDuration[effect].Set(entry.duration);sourceId[effect].Set(entry.source);
                if(AbilityRegistry::Find(entry.type))RemoveHookImpl(self,effect,nullptr);else originalRemove(self,effect,nullptr);}
            removeType[effect].Set(type);removeDuration[effect].Set(Effects::AbilityRemoval::Complete);sourceId[effect].Set(priorSource);
            Abilities::RandomKeyword::Save(static_cast<BNM::IL2CPP::Il2CppObject*>(target),{});return;
        }
        BNM::MonoType* componentType=nullptr;
        auto* adapter=AbilityRegistry::Find(type);
        if(adapter) {
            const char* name=adapter->storage==AbilityStorage::Marker?(type==24?"GrantedMultishot":"GrantedAdjacentAttacks"):adapter->name;
            componentType=BNM::Class("PvZCards.Engine.Components",name).GetMonoType();
        } else {
            auto get=BNM::Class("PvZCards.Core.Utilities","GrantableAbilityTypeUtils").GetMethod("GetComponentType",1).cast<BNM::MonoType*>();
            if(!get.IsValid() || type<1 || type>18)return;componentType=get[static_cast<void*>(nullptr)](type);
        }
        auto has=BNM::Class("PvZCards.Engine","Entity").GetMethod("HasComponent",1).cast<bool>();
        auto remove=BNM::Class("PvZCards.Engine","Entity").GetMethod("RemoveComponent",1).cast<void*>();
        bool removed=componentType && has[target](componentType);
        if(removed)remove[target](componentType);
        if(adapter && adapter->storage==AbilityStorage::Marker) {
            auto* marker=BNM::Class("PvZCards.Engine.Components",adapter->name).GetMonoType();
            if(marker && has[target](marker)){remove[target](marker);removed=true;}
        }
        if(removed){
            if(!Core::Performance::aiDepth)Systems::ZoneTriggeredAbilityPresentationSystem::frameStatsDirty=true;
            PublishAbilityRemoved(removeRemover[self].Get(),target,type);
        }
    }

    static void RemoveHook(void* self, void* effect, const void* method) {

        Systems::ZoneTriggeredAbilityPresentationSystem::AuditOwnedEffect(3, self,
            static_cast<Systems::ZoneTriggeredAbilityPresentationSystem::Obj*>(effect),
            [&] { if(effect && removeDuration[effect].Get()==Effects::AbilityRemoval::Complete)RemoveCompletely(self,effect);else Abilities::RandomKeyword::Remove(self,effect,[&]{RemoveHookImpl(self,effect,method);}); });
    }

    inline void ExpireModel(void* model,void* remover,int duration) {
        Core::Performance::Scope timing(Core::Performance::Area::AbilityExpiry);
        if(!model || !remover)return;
        auto api=Engine::EntityAccess::Api();
        auto* list = model ? api.entities[model].Get() : nullptr;
        if (!Engine::EntityAccess::Valid(list)) return;
        for (int i = 0, n = list->size; i < n; ++i) {
            auto* entity = list->items->m_Items[i];
            AbilityRegistry::ForEach([&](const AbilityAdapter& adapter) {
                // Most model entities have no custom abilities. Inspect their
                // existing components before doing native reflection or expiry.
                auto* component=Engine::EntityAccess::Component(static_cast<BNM::IL2CPP::Il2CppObject*>(entity),adapter.storageComponent?adapter.storageComponent:adapter.name);
                if(!component)return;
                if(adapter.storage!=AbilityStorage::Numeric && !GrantableAbilityRuntime::HasDuration(component,duration))return;
                RemoveCustomAbility(remover, entity, adapter, duration, 0, true);
            });
        }
    }

    inline void Expire(void* finder,void* remover,int duration){
        auto modelField=finderModel;
        ExpireModel(finder?modelField[finder].Get():nullptr,remover,duration);
    }
    // Stock abilities and custom abilities share the same EffectDuration enum,
    // but the stock systems only scan EndOfTurn and NextFighter. At new boundaries
    // use the real stock remover for built-in GrantableAbility components, which
    // also creates the normal AbilityRemovedRecord for replay/presentation.
    inline void ExpireStock(Engine::EffectDurations::Obj* model,void* remover,int duration){
        if(!model || !remover)return;
        static auto resolve=BNM::Class("PvZCards.Core.Utilities","GrantableAbilityTypeUtils")
            .GetMethod("GetComponentType",1).cast<BNM::MonoType*>();
        static auto tryRemove=BNM::Class("PvZCards.Core.Systems","GrantableAbilityRemover")
            .GetMethod("TryRemoveAbility",2).cast<void>();
        if(!resolve.IsValid() || !tryRemove.IsValid())return;
        auto api=Engine::EntityAccess::Api();
        auto* entities=api.entities.IsValid()?api.entities[model].Get():nullptr;
        if(!Engine::EntityAccess::Valid(entities))return;
        auto removeDuration=GrantableAbilityRuntime::removeAllCountersForDuration;
        for(int i=0,n=entities->size;i<n;++i){
            auto* entity=entities->items->m_Items[i];if(!entity)continue;
            for(int ability=1;ability<=18;++ability){
                auto* type=resolve[static_cast<void*>(nullptr)](ability);
                if(!type)continue;
                auto* component=Engine::Match::Component(entity,type,false);
                if(!component || !GrantableAbilityRuntime::HasDuration(component,duration))continue;
                removeDuration[component](duration);
                tryRemove[remover](entity,component);
            }
        }
    }
    inline void ExpireAdditional(Engine::EffectDurations::Obj* model,int duration){
        if(duration<=2 || !Engine::EffectDurations::Known(duration))return;
        auto api=Engine::EntityAccess::Api();
        auto* list=model && api.entities.IsValid()?api.entities[model].Get():nullptr;
        if(!Engine::EntityAccess::Valid(list))return;
        Engine::EffectDurations::Obj* instances=nullptr;
        for(int i=0;i<list->size && !instances;++i)
            instances=Engine::Match::Instances(list->items->m_Items[i]);
        auto root=Engine::Match::Service(instances,
            BNM::Class("PvZCards.Core.Systems","GrantableAbilityRemover"));
        if(!root || !root->Get()){
            LOG_ERR("CustomComponents/Duration: missing GrantableAbilityRemover duration=%d",duration);return;
        }
        ExpireModel(model,root->Get(),duration);
        ExpireStock(model,root->Get(),duration);
        Abilities::RandomKeyword::Expire(model,duration);
        if(!Core::Performance::aiDepth)
            Systems::ZoneTriggeredAbilityPresentationSystem::frameStatsDirty=true;
    }

    static void TurnEndHook(void* self, void* effect, const void* method) {
        Core::Performance::Scope timing(Core::Performance::Area::Maintenance,"turn-ability-expiry");
        // The stock TurnEndEffect (not a per-lane combat-end effect) is the
        // authoritative boundary. Enqueue only AFTER stock end-turn effects,
        // preserving native presentation ordering. Withering::Schedule also
        // prevents duplicate queue entries if a turn end is retried.
        auto* finder=turnFinder[self].Get();
        auto* model=static_cast<BNM::IL2CPP::Il2CppObject*>(finder?finderModel[finder].Get():nullptr);
        auto* instances=static_cast<BNM::IL2CPP::Il2CppObject*>(self);
        static auto instancesField=BNM::Class("PvZCards.Core.Systems","EndOfTurnAbilityRemovalSystem").GetField("<Instances>k__BackingField").cast<BNM::IL2CPP::Il2CppObject*>();
        auto* manager=instances && instancesField.IsValid()?instancesField[instances].Get():nullptr;
        if(model && manager)Abilities::Withering::Schedule(manager,model);
        // Capture the action while its duration counter still exists. Stock
        // expiration can remove a one-turn Withering grant in this call.
        originalTurnEnd(self, effect, method);
        if(!Core::Performance::aiDepth)Systems::ZoneTriggeredAbilityPresentationSystem::frameStatsDirty=true;
        Expire(turnFinder[self].Get(), turnRemover[self].Get(), 1);
        Abilities::RandomKeyword::Expire(static_cast<Abilities::RandomKeyword::Obj*>(model),1);
        Engine::EffectDurations::Emit(model,1);
    }
    static void NextFighterHook(void* self, const void* method) {
        originalNextFighter(self, method); Systems::ZoneTriggeredAbilityPresentationSystem::frameStatsDirty=true; Expire(nextFinder[self].Get(), nextRemover[self].Get(), 2);
        auto* finder=nextFinder[self].Get();
        auto* model=static_cast<BNM::IL2CPP::Il2CppObject*>(finder?finderModel[finder].Get():nullptr);
        Abilities::RandomKeyword::Expire(model,2);
        Engine::EffectDurations::Emit(model,2);
    }

    inline bool Initialize() {
        auto effect = BNM::Class("PvZCards.Engine", "Effect");
        auto entity = BNM::Class("PvZCards.Engine", "Entity");
        auto model = BNM::Class("PvZCards.Engine", "EntityModel");
        auto finder = BNM::Class("PvZCards.Engine", "EntityFinder");
        auto grant = BNM::Class("PvZCards.Engine.Effects", "GrantAbilityEffect");
        auto remove = BNM::Class("PvZCards.Engine.Effects", "RemoveGrantAbilityEffect");
        auto gs = BNM::Class("PvZCards.Core.Systems", "GrantAbilitySystem");
        auto history = BNM::Class("PvZCards.Engine", "History");
        auto effectRecord = BNM::Class("PvZCards.Engine.Records", "EffectRecord");
        auto abilityGrantedRecord = BNM::Class("PvZCards.Engine.Records", "AbilityGrantedRecord");
        auto abilityRemovedRecord = BNM::Class("PvZCards.Engine.Records", "AbilityRemovedRecord");
        auto record = BNM::Class("PvZCards.Engine", "Record");
        auto grantableAbilityType = BNM::Class("PvZCards.Engine.Components", "GrantableAbilityType");
        auto systemInt32 = BNM::Class("System", "Int32");
        auto rs = BNM::Class("PvZCards.Core.Systems", "RemoveGrantAbilitySystem");
        auto ts = BNM::Class("PvZCards.Core.Systems", "EndOfTurnAbilityRemovalSystem");
        auto ns = BNM::Class("PvZCards.Core.Systems", "NextFighterAbilityRemovalSystem");
        auto grantableAbilityRemover = BNM::Class("PvZCards.Core.Systems", "GrantableAbilityRemover");
        CC_DIAG("CustomComponents/GrantAbility/INIT: entered");
#define GRANT_CHECK_CLASS(v) if (!(v).IsValid()) LOG_ERR("CustomComponents/GrantAbility/INIT: missing class " #v);
        GRANT_CHECK_CLASS(effect); GRANT_CHECK_CLASS(entity); GRANT_CHECK_CLASS(model);
        GRANT_CHECK_CLASS(finder); GRANT_CHECK_CLASS(grant); GRANT_CHECK_CLASS(remove);
        GRANT_CHECK_CLASS(gs); GRANT_CHECK_CLASS(history); GRANT_CHECK_CLASS(effectRecord);
        GRANT_CHECK_CLASS(abilityGrantedRecord); GRANT_CHECK_CLASS(abilityRemovedRecord);
        GRANT_CHECK_CLASS(record); GRANT_CHECK_CLASS(grantableAbilityType);
        GRANT_CHECK_CLASS(systemInt32); GRANT_CHECK_CLASS(rs); GRANT_CHECK_CLASS(ts);
        GRANT_CHECK_CLASS(ns); GRANT_CHECK_CLASS(grantableAbilityRemover);
#undef GRANT_CHECK_CLASS
        if (!effect.IsValid() || !entity.IsValid() || !model.IsValid() || !finder.IsValid() ||
            !grant.IsValid() || !remove.IsValid() || !gs.IsValid() || !history.IsValid() ||
            !effectRecord.IsValid() || !abilityGrantedRecord.IsValid() || !abilityRemovedRecord.IsValid() ||
            !record.IsValid() || !grantableAbilityType.IsValid() || !systemInt32.IsValid() || !rs.IsValid() ||
            !ts.IsValid() || !ns.IsValid() || !grantableAbilityRemover.IsValid()) return false;
        sourceId = effect.GetField("SourceId"); targetId = effect.GetField("TargetId");
        grantType = grant.GetField("GrantableAbilityType"); grantDuration = grant.GetField("Duration");
        removeType = remove.GetField("GrantableAbilityType"); removeDuration = remove.GetField("Duration");
        abilityValue = grant.GetMethod("get_AbilityValue", 0);
        grantModel = gs.GetField("<Entities>k__BackingField");
        grantHistory = gs.GetField("<History>k__BackingField");
        removeModel = rs.GetField("<Model>k__BackingField");
        removeRemover = rs.GetField("<GrantableAbilityRemover>k__BackingField");
        removerHistory = grantableAbilityRemover.GetField("<History>k__BackingField");
        historyAddRecord = history.GetMethod("AddRecord", {std::string_view("recordType")});
        recordSetDefaults = effectRecord.GetMethod("SetDefaultIdsFromEffect", 1);
        recordSetAbilityType = abilityGrantedRecord.GetMethod("set_AbilityType", 1);
        recordSetAbilityValue = abilityGrantedRecord.GetMethod("set_AbilityValue", 1);
        abilityGrantedRecordType = abilityGrantedRecord.GetMonoType();
        abilityRemovedRecordType = abilityRemovedRecord.GetMonoType();
        auto recordSetValue = record.GetMethod("SetValue", 2);
        if (recordSetValue.IsValid()) {
            removedRecordSetTargetId = recordSetValue.GetGeneric({systemInt32.GetCompileTimeClass()}).cast<void>();
            removedRecordSetAbilityType = recordSetValue.GetGeneric({grantableAbilityType.GetCompileTimeClass()}).cast<void>();
        }
        turnFinder = ts.GetField("<EntityFinder>k__BackingField");
        turnRemover = ts.GetField("<GrantableAbilityRemover>k__BackingField");
        nextFinder = ns.GetField("<EntityFinder>k__BackingField");
        nextRemover = ns.GetField("<GrantableAbilityRemover>k__BackingField");
        finderModel = finder.GetField("Model"); allEntities = model.GetMethod("GetAllEntities", 0);
        entityById = model.GetMethod("GetEntityById", 1);
        entityId = entity.GetMethod("get_Id", 0);
        auto gp = gs.GetMethod("ProcessEffect", 1), rp = rs.GetMethod("ProcessEffect", 1);
        auto tp = ts.GetMethod("ProcessEffect", 1), np = ns.GetMethod("AttemptEffectRemoval", 0);
#define GRANT_CHECK_LOOKUP(v) if (!(v).IsValid()) LOG_ERR("CustomComponents/GrantAbility/INIT: missing lookup " #v);
        GRANT_CHECK_LOOKUP(sourceId); GRANT_CHECK_LOOKUP(targetId);
        GRANT_CHECK_LOOKUP(grantType); GRANT_CHECK_LOOKUP(grantDuration);
        GRANT_CHECK_LOOKUP(removeType); GRANT_CHECK_LOOKUP(removeDuration);
        GRANT_CHECK_LOOKUP(abilityValue); GRANT_CHECK_LOOKUP(grantModel);
        GRANT_CHECK_LOOKUP(grantHistory); GRANT_CHECK_LOOKUP(historyAddRecord);
        GRANT_CHECK_LOOKUP(recordSetDefaults); GRANT_CHECK_LOOKUP(recordSetAbilityType);
        GRANT_CHECK_LOOKUP(recordSetAbilityValue);
        if (!abilityGrantedRecordType) LOG_ERR("CustomComponents/GrantAbility/INIT: missing abilityGrantedRecordType");
        if (!abilityRemovedRecordType) LOG_ERR("CustomComponents/GrantAbility/INIT: missing abilityRemovedRecordType");
        GRANT_CHECK_LOOKUP(removedRecordSetTargetId);
        GRANT_CHECK_LOOKUP(removedRecordSetAbilityType);
        GRANT_CHECK_LOOKUP(removeModel); GRANT_CHECK_LOOKUP(removeRemover);
        GRANT_CHECK_LOOKUP(removerHistory); GRANT_CHECK_LOOKUP(turnFinder);
        GRANT_CHECK_LOOKUP(turnRemover); GRANT_CHECK_LOOKUP(nextFinder);
        GRANT_CHECK_LOOKUP(nextRemover); GRANT_CHECK_LOOKUP(entityId);
        GRANT_CHECK_LOOKUP(finderModel); GRANT_CHECK_LOOKUP(allEntities);
        GRANT_CHECK_LOOKUP(entityById);
        GRANT_CHECK_LOOKUP(gp); GRANT_CHECK_LOOKUP(rp);
        GRANT_CHECK_LOOKUP(tp); GRANT_CHECK_LOOKUP(np);
#undef GRANT_CHECK_LOOKUP
        if (!sourceId.IsValid() || !targetId.IsValid() || !grantType.IsValid() || !grantDuration.IsValid() ||
            !removeType.IsValid() || !removeDuration.IsValid() || !abilityValue.IsValid() ||
            !grantModel.IsValid() || !grantHistory.IsValid() || !historyAddRecord.IsValid() ||
            !recordSetDefaults.IsValid() || !recordSetAbilityType.IsValid() || !recordSetAbilityValue.IsValid() ||
            !abilityGrantedRecordType || !abilityRemovedRecordType || !removedRecordSetTargetId.IsValid() ||
            !removedRecordSetAbilityType.IsValid() || !removeModel.IsValid() || !removeRemover.IsValid() ||
            !removerHistory.IsValid() || !turnFinder.IsValid() || !turnRemover.IsValid() ||
            !nextFinder.IsValid() || !nextRemover.IsValid() || !entityId.IsValid() ||
            !finderModel.IsValid() || !allEntities.IsValid() || !entityById.IsValid() || !gp.IsValid() ||
            !rp.IsValid() || !tp.IsValid() || !np.IsValid()) return false;
        CC_DIAG("CustomComponents/GrantAbility/INIT: core metadata resolved");
        if (!GrantAbilitySerialization::Initialize()) {
            LOG_ERR("CustomComponents/GrantAbility/INIT: serialization FAILED");
            return false;
        }
        CC_DIAG("CustomComponents/GrantAbility/INIT: serialization ready");
        if (!GrantAbilityPresentation::Initialize()) {
            LOG_ERR("CustomComponents/GrantAbility/INIT: presentation FAILED");
            return false;
        }
        CC_DIAG("CustomComponents/GrantAbility/INIT: presentation ready");

        // Enable GrantAbilitySystem + RemoveGrantAbilitySystem and both duration-removal systems.
        CustomComponents::Core::Hooks::Install(gp, GrantHook, originalGrant);
        if (!originalGrant) {
            LOG_ERR("CustomComponents/GrantAbility: GrantAbilitySystem::ProcessEffect hook failed");
            return false;
        }

        CustomComponents::Core::Hooks::Install(rp, RemoveHook, originalRemove);
        if (!originalRemove) {
            LOG_ERR("CustomComponents/GrantAbility: RemoveGrantAbilitySystem::ProcessEffect hook failed");
            return false;
        }

        CustomComponents::Core::Hooks::Install(tp, TurnEndHook, originalTurnEnd);
        if (!originalTurnEnd) {
            LOG_ERR("CustomComponents/GrantAbility: EndOfTurnAbilityRemovalSystem::ProcessEffect hook failed");
            return false;
        }

        CustomComponents::Core::Hooks::Install(np, NextFighterHook, originalNextFighter);
        if (!originalNextFighter) {
            LOG_ERR("CustomComponents/GrantAbility: NextFighterAbilityRemovalSystem::AttemptEffectRemoval hook failed");
            return false;
        }

        if(!Engine::AbilityDurationEvents::expire.Add(ExpireAdditional))return false;

        CC_DIAG(
            "CustomComponents/GrantAbility: registry-driven Grant + Remove + "
            "EndOfTurn(duration=1) + NextFighter(duration=2) hooks ENABLED"
        );
        return true;
    }
}

