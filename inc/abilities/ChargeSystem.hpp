#include "core/HookRegistry.hpp"
#pragma once
#include "diagnostics/DiagnosticLogging.hpp"
#include <BNM/Class.hpp>
#include <BNM/Field.hpp>
#include <BNM/Method.hpp>

#include "abilities/Charge.hpp"
#include "queries/LaneQueries.hpp"
#include "core/Performance.hpp"
#include "core/MetadataBinding.hpp"
#include "core/CustomComponentRegistry.hpp"
#include "abilities/GrantHistory.hpp"
#include "log.h"

namespace CustomComponents::Systems {
    namespace ChargeSystem {
        using ProcessBlockableDamageFn =
            void (*)(void* self, void* effect, void* targetEntity, const void* method);
        using GetChargeAmountFn =
            int (*)(void* self, void* blocker, const void* method);
        inline ProcessBlockableDamageFn originalProcessBlockableDamage = nullptr;
        inline GetChargeAmountFn originalGetChargeAmount = nullptr;


        inline BNM::Field<int> sourceId;
        inline BNM::Field<int> targetId;
        inline BNM::Field<int> laneId;
        inline BNM::Method<int> getDamageAmount;
        inline BNM::Field<void*> entityModel;
        inline BNM::Method<void*> getEntityById;
        inline BNM::Method<bool> entityHasComponent;
        inline BNM::Method<void*> entityGetComponent;
        inline BNM::MonoType* monoType = nullptr;

        // Team-Up uses the highest active signed Charge total among allied fighters in the lane.
        inline BNM::MonoType* ownerMonoType = nullptr;
        inline BNM::Field<int> ownerIdField;
        inline BNM::MonoType* laneMonoType = nullptr;
        inline BNM::Method<void*> getFightersForPlayer;

        // Scoped to the current blockable-damage call.
        inline thread_local bool activeCharge = false;
        inline thread_local int activeChargeAmount = 0;
        inline void(*originalRecordCharge)(void*,int,int,int,const void*)=nullptr;
        inline void RecordCharge(void* self,int meter,int player,int amount,const void* method){
            if(activeCharge && !Core::Performance::aiDepth)LOG_INFO("CustomComponents/Charge/RECORD: player=%d meter=%d amount=%d",player,meter,amount);
            originalRecordCharge(self,meter,player,amount,method);
        }

        inline bool TryGetTeamUpChargeAmount(
            void* blockingSystem,
            void* effect,
            int& outAmount
        ) {
            outAmount = 0;

            if (!blockingSystem || !effect || !monoType || !ownerMonoType ||
                !laneMonoType || !ownerIdField.IsValid() ||
                !getFightersForPlayer.IsValid()) {
                return false;
            }

            void* model = Core::Metadata::Bind(entityModel,blockingSystem).Get();
            if (!model) return false;

            const int source = Core::Metadata::Bind(sourceId,effect).Get();
            if (source < 0) return false;

            void* sourceEntity = Engine::EntityAccess::Find(static_cast<BNM::IL2CPP::Il2CppObject*>(model),source);
            if (!sourceEntity) return false;

            // The attacking fighter must have Charge before Team-Up can extend it.
            int bestAmount = 0;
            if (!Abilities::ChargeValues::Read(sourceEntity,bestAmount)) return false;

            void* owner = Core::Metadata::Bind(entityGetComponent,sourceEntity)(ownerMonoType);
            if (!owner) {
                outAmount = bestAmount;
                return true;
            }
            const int ownerId = Core::Metadata::Bind(ownerIdField,owner).Get();

            // Team-Up belongs to the source's actual lane, not the lane hit.
            // A multi-lane attack must not borrow another lane's Charge.
            void* laneEntity = Queries::LaneTopology::LaneEntity(
                static_cast<BNM::IL2CPP::Il2CppObject*>(model),
                static_cast<BNM::IL2CPP::Il2CppObject*>(sourceEntity));
            if (!laneEntity) {
                outAmount = bestAmount;
                return true;
            }

            void* lane = Core::Metadata::Bind(entityGetComponent,laneEntity)(laneMonoType);
            if (!lane) {
                outAmount = bestAmount;
                return true;
            }

            void* fighters = Core::Metadata::Bind(getFightersForPlayer,lane)(ownerId);
            if (!fighters) {
                outAmount = bestAmount;
                return true;
            }

            // Resolve List<int> through its managed API rather than its memory layout.
            BNM::Class fightersClass(
                reinterpret_cast<BNM::IL2CPP::Il2CppObject*>(fighters)
            );
            auto getCount = fightersClass.GetMethod("get_Count", 0).cast<int>();
            auto getItem = fightersClass.GetMethod("get_Item", 1).cast<int>();

            if (!getCount.IsValid() || !getItem.IsValid()) {
                outAmount = bestAmount;
                return true;
            }

            const int count = getCount[fighters]();
            for (int i = 0; i < count; ++i) {
                const int fighterId = getItem[fighters](i);
                if (fighterId == source) continue;

                void* fighterEntity = Engine::EntityAccess::Find(static_cast<BNM::IL2CPP::Il2CppObject*>(model),fighterId);
                if (!fighterEntity) continue;

                int fighterAmount=0;
                if (!Abilities::ChargeValues::Read(fighterEntity,fighterAmount)) continue;
                if (fighterAmount > bestAmount) {
                    bestAmount = fighterAmount;
                }

            }

            outAmount = bestAmount;


            return true;
        }

        inline void ProcessBlockableDamageHook(
            void* self, void* effect, void* targetEntity, const void* method
        ) {
            const bool previousActive = activeCharge;
            const int previousAmount = activeChargeAmount;

            int amount = 0;
            if (TryGetTeamUpChargeAmount(self, effect, amount)) {
                activeCharge = true;
                activeChargeAmount = amount;

            }
            else {
                activeCharge = false;
                activeChargeAmount = 0;
            }

            if(!Core::Performance::aiDepth && effect){
                static std::atomic<unsigned> samples{0};
                if(samples.fetch_add(1)<100){
                    auto* model=static_cast<BNM::IL2CPP::Il2CppObject*>(Core::Metadata::Bind(entityModel,self).Get());
                    const int source=Core::Metadata::Bind(sourceId,effect).Get();
                    auto* entity=Engine::EntityAccess::Find(model,source);
                    auto* charge=Abilities::ChargeValues::Get(entity,false);
                    auto* rows=Abilities::ChargeValues::LegacyRows(charge);
                    LOG_INFO("CustomComponents/Charge/RESOLVE: source=%d target=%d component=%d legacyRows=%d migrated=%d active=%d amount=%d",source,Core::Metadata::Bind(targetId,effect).Get(),int(charge!=nullptr),rows?rows->size:-1,int(charge && charge->ChargeAmount),int(activeCharge),activeChargeAmount);
                }
            }
            originalProcessBlockableDamage(self, effect, targetEntity, method);

            activeCharge = previousActive;
            activeChargeAmount = previousAmount;
        }

        inline int(*originalChargeMeter)(void*,void*,int,const void*)=nullptr;
        inline int ChargeMeter(void* self,void* blocker,int amount,const void* method){
            static auto meter=BNM::Class("PvZCards.Engine.Components","SuperBlocker").GetField("MeterValue").cast<int>();
            const bool trace=activeCharge && !Core::Performance::aiDepth && blocker && meter.IsValid();
            int before=trace?Core::Metadata::Bind(meter,blocker).Get():0;
            int result=originalChargeMeter(self,blocker,amount,method);
            if(trace)LOG_INFO("CustomComponents/Charge/METER: amount=%d before=%d after=%d",amount,before,Core::Metadata::Bind(meter,blocker).Get());
            return result;
        }

        inline int GetChargeAmountHook(void* self, void* blocker, const void* method) {
            if (activeCharge) {
                return activeChargeAmount;
            }

            return originalGetChargeAmount(self, blocker, method);
        }

        // Native resetter is the common path for bounce, death/reset and
        // transform cleanup. Preserve its authored counter reset; release all
        // signed grants and let the surviving authored rows migrate again.
        using Obj=BNM::IL2CPP::Il2CppObject;
        inline void(*originalReset)(void*,Obj*,const void*)=nullptr;
        inline void Reset(void* self,Obj* card,const void* method){
            const auto* adapter=AbilityRegistry::Find(Abilities::ChargeValues::Id);
            auto* component=Abilities::ChargeValues::Get(card,false);
            const auto before=component && adapter?Abilities::GrantHistory::Capture(card,*adapter):std::string{};
            if(component){
                auto* instances=static_cast<Obj*>(Core::Metadata::Bind(NumericAbility::instancesField,card).Get());
                component->ClearNumeric(instances);
            }
            originalReset(self,card,method);
            if(component && adapter && before!=Abilities::GrantHistory::Capture(card,*adapter))
                Abilities::GrantHistory::Changed(card,*adapter,before,-1,-1,-1,true);
        }

        inline bool RegisterComponent() {
            auto chargeClass = BNM::Class("PvZCards.Engine.Components", "Charge");
            if (!chargeClass.IsValid()) {
                LOG_ERR("CustomComponents/Charge: managed class was not registered");
                return false;
            }

            if (!CustomComponentRegistry::FindByName("PvZCards.Engine.Components", "Charge")) {
                if (!CustomComponentRegistry::Register({
                        "Charge",
                        "PvZCards.Engine.Components",
                        "EngineLib.dll",
                        "GrantableAbility",
                        "PvZCards.Engine.Components",
                        "EngineLib.dll"
                    })) {
                    LOG_ERR("CustomComponents/Charge: registry registration failed");
                    return false;
                }
            }

            auto* descriptor =
                CustomComponentRegistry::FindByName("PvZCards.Engine.Components", "Charge");
            monoType = descriptor ? descriptor->monoType : nullptr;
            auto chargeDeepCopy = chargeClass.GetMethod("DeepCopyFrom", 2);
            auto chargePoolReturn = chargeClass.GetMethod("HandleReturnToPool", 1);

            if (!monoType || !chargeDeepCopy.IsValid() || !chargePoolReturn.IsValid()) {
                LOG_ERR("CustomComponents/Charge: MonoType/lifecycle initialization failed");
                return false;
            }

            if(!Abilities::ChargeValues::Initialize())return false;
            return Core::Hooks::Install(BNM::Class("PvZCards.Core.Systems.Utilities","GrantableAbilityResetter").GetMethod("Reset",1),Reset,originalReset);
        }

        inline bool ResolveEngineApiAndInstallHooks() {
            auto effectClass = BNM::Class("PvZCards.Engine", "Effect");
            auto entityModelClass = BNM::Class("PvZCards.Engine", "EntityModel");
            auto entityClass = BNM::Class("PvZCards.Engine", "Entity");
            auto ownerClass = BNM::Class("PvZCards.Engine.Components", "Owner");
            auto laneClass = BNM::Class("PvZCards.Engine.Components", "Lane");
            auto damageClass = BNM::Class("PvZCards.Engine.Effects", "DamageEffect");
            auto blockingClass = BNM::Class("PvZCards.Core.Systems", "HeroBlockingSystem");
            auto meterClass = BNM::Class(
                "PvZCards.Core.Systems.Utilities", "HeroBlockMeterModifier"
            );

            if (!effectClass.IsValid() || !entityModelClass.IsValid() ||
                !entityClass.IsValid() || !ownerClass.IsValid() || !laneClass.IsValid() ||
                !damageClass.IsValid() || !blockingClass.IsValid() || !meterClass.IsValid()) {
                LOG_ERR("CustomComponents/Charge: required engine classes were not found");
                return false;
            }

            sourceId = effectClass.GetField("SourceId");
            targetId = effectClass.GetField("TargetId");
            laneId = damageClass.GetField("LaneId");
            getDamageAmount = damageClass.GetMethod("get_DamageAmount", 0);
            entityModel = blockingClass.GetField("<EntityModel>k__BackingField");
            getEntityById = entityModelClass.GetMethod("GetEntityById", 1);
            entityHasComponent = entityClass.GetMethod("HasComponent", 1);
            entityGetComponent = entityClass.GetMethod("GetComponent", 1);
            ownerMonoType = ownerClass.GetMonoType();
            ownerIdField = ownerClass.GetField("OwnerId");
            laneMonoType = laneClass.GetMonoType();
            getFightersForPlayer = laneClass.GetMethod("GetFightersForPlayer", 1);

            if (!sourceId.IsValid() || !targetId.IsValid() || !laneId.IsValid() ||
                !getDamageAmount.IsValid() || !entityModel.IsValid() ||
                !getEntityById.IsValid() || !entityHasComponent.IsValid() ||
                !entityGetComponent.IsValid() || !ownerMonoType || !ownerIdField.IsValid() ||
                !laneMonoType || !getFightersForPlayer.IsValid()) {
                LOG_ERR("CustomComponents/Charge: required engine fields/methods were not found");
                return false;
            }

            auto processBlockableDamage = blockingClass.GetMethod("ProcessBlockableDamage", 2);
            auto getChargeAmount = meterClass.GetMethod("GetChargeAmount", 1);

            if (!processBlockableDamage.IsValid() || !getChargeAmount.IsValid()) {
                LOG_ERR("CustomComponents/Charge: required gameplay hook targets were not found");
                return false;
            }

            CustomComponents::Core::Hooks::Install(
                processBlockableDamage, ProcessBlockableDamageHook, originalProcessBlockableDamage
            );
            CustomComponents::Core::Hooks::Install(getChargeAmount, GetChargeAmountHook, originalGetChargeAmount);

            if(!Core::Hooks::Install(meterClass.GetMethod("ChargeMeter",2),ChargeMeter,originalChargeMeter))LOG_ERR("CustomComponents/Charge: meter tracing unavailable");
            auto recorder=BNM::Class("PvZCards.Core.Systems.Utilities","BlockRecorder");
            auto record=recorder.GetMethod("RecordChargeBlockMeter",3);
            if(record.IsValid())Core::Hooks::Install(record,RecordCharge,originalRecordCharge);
            if (!originalProcessBlockableDamage || !originalGetChargeAmount) {
                LOG_ERR("CustomComponents/Charge: gameplay hook installation failed");
                return false;
            }

            CC_DIAG("CustomComponents/Charge: ready");
            return true;
        }

    } // namespace ChargeSystem

    // Registers Charge and installs its runtime integration.
    inline bool InitializeCharge() {
        return ChargeSystem::RegisterComponent() &&
            ChargeSystem::ResolveEngineApiAndInstallHooks();
    }

} // namespace CustomComponents::Systems