#pragma once
#include <BNM/ClassesManagement.hpp>
#include <BNM/Il2CppHeaders.hpp>
#include "abilities/CustomAbilityIds.hpp"
#include "abilities/GrantableAbilityRuntime.hpp"
#include "core/ComponentLifecycle.hpp"
#include "core/ManagedReference.hpp"
#include "core/NativeConstruction.hpp"
#include "core/CustomComponentRegistry.hpp"
#include "core/CustomFieldBridgeSystem.hpp"
#include "engine/EntityAccess.hpp"
#include <BNM/Exceptions.hpp>
#include <atomic>

namespace CustomComponents::Traits {
    using ChargeObj=BNM::IL2CPP::Il2CppObject;
    // Keep the inherited Counters field as a backwards-compatible authored
    // template, never as storage for new runtime grants. ChargeAmount owns
    // all evaluated signed values and is copied independently per model.
    struct Charge : ChargeObj {
        std::uint8_t inherited[8]{};
        ChargeObj* ChargeAmount=nullptr;
        BNM_CustomClass(Charge,
            BNM::CompileTimeClassBuilder("PvZCards.Engine.Components", "Charge", "EngineLib.dll").Build(),
            BNM::CompileTimeClassBuilder("PvZCards.Engine.Components", "GrantableAbility", "EngineLib.dll").Build(), {});
        BNM_CustomField(ChargeAmount,BNM::CompileTimeClassBuilder("PvZCards.Engine.Components.Data","ModifiableInt","EngineLib.dll").Build(),"ChargeAmount");
        void Construct(){Core::NativeConstruction::Base(this);}
        BNM_CustomMethod(Construct,false,BNM::Defaults::Get<void>(),".ctor");
        bool Assign(ChargeObj* value){
            if(!Core::ManagedRuntime::writeBarrier)return false;
            Core::ManagedRuntime::writeBarrier(this,reinterpret_cast<void**>(&ChargeAmount),value);
            return true;
        }
        void ClearNumeric(ChargeObj* instances){
            if(ChargeAmount && instances)Core::Metadata::Bind(NumericAbility::returnModifiers,ChargeAmount)(instances);
            Assign(nullptr);
        }
        void DeepCopyFrom(ChargeObj* source,ChargeObj* instances){
            if(source==this)return;
            ClearNumeric(instances);
            // Explicit base invocation: do not depend on BNM origin discovery
            // for manually repaired interface/concrete lifecycle slots.
            static const auto baseCopy=BNM::Class("PvZCards.Engine.Components","GrantableAbility").GetMethod("DeepCopyFrom",2).cast<void>();
            Core::Metadata::Bind(baseCopy,this)(source,instances);
            auto* other=reinterpret_cast<Charge*>(source);
            if(!other || !other->ChargeAmount)return; // authored template is migrated on first use
            auto* value=static_cast<ChargeObj*>(NumericAbility::NewValue());
            Core::ManagedRuntime::Root root(value);
            if(!value || !Assign(value)){LOG_ERR("CustomComponents/Charge: numeric copy allocation failed");return;}
            Core::Metadata::Bind(NumericAbility::copyValue,value)(other->ChargeAmount,instances);
        }
        void HandleReturnToPool(ChargeObj* instances){
            ClearNumeric(instances);
            static const auto baseReturn=BNM::Class("PvZCards.Engine.Components","GrantableAbility").GetMethod("HandleReturnToPool",1).cast<void>();
            Core::Metadata::Bind(baseReturn,this)(instances);
        }
        BNM_CustomMethod(DeepCopyFrom,false,BNM::Defaults::Get<void>(),"DeepCopyFrom",BNM::Defaults::Get<ChargeObj*>(),BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build());
        BNM_CustomMethod(HandleReturnToPool,false,BNM::Defaults::Get<void>(),"HandleReturnToPool",BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build());
    };
    static_assert(sizeof(Charge)==sizeof(ChargeObj)+2*sizeof(void*));
}

namespace CustomComponents::Abilities::ChargeValues {
    using Obj=Traits::ChargeObj;
    using Component=Traits::Charge;
    inline constexpr int Id=CustomAbilityIds::ToNative(CustomAbilityIds::Id::Charge);
    inline BNM::MonoType* type=nullptr;
    inline BNM::Method<bool> has;
    inline BNM::Method<void*> get,add;
    using CounterRows=BNM::Structures::Mono::List<GrantableAbilityRuntime::CounterEntry>;
    inline CounterRows* LegacyRows(Component* component){
        auto* group=component?Core::Metadata::Bind(GrantableAbilityRuntime::countersField,component).Get():nullptr;
        auto* rows=group?static_cast<CounterRows*>(Core::Metadata::Bind(GrantableAbilityRuntime::entriesField,group).Get()):nullptr;
        return Engine::EntityAccess::Valid(rows)?rows:nullptr;
    }
    inline void RestoreAuthoredCounters(Obj*,Obj* object,Obj* properties){
        // Stock normally fills the inherited readonly group. Recover only an
        // authored, nonempty group that was omitted on an injected class.
        if(!object || !object->klass || !object->klass->name || std::string_view(object->klass->name)!="Charge")return;
        namespace Bridge=Systems::CustomFieldBridgeSystem;
        auto* component=static_cast<Component*>(object);
        auto* authored=Bridge::DictionaryValue(properties,"Counters");
        if(!authored)return;
        auto* rows=LegacyRows(component);
        if(rows && rows->size>0)return;
        auto* group=Core::Metadata::Bind(GrantableAbilityRuntime::countersField,component).Get();
        if(!group)return;
        auto* authoredRows=Bridge::DictionaryValue(authored,"Counters");
        if(!authoredRows)return;
        static const auto cls=BNM::Class("PvZCards.Core.Serialization.Components.Data","ModifiableCounterGroupDeserializer");
        static const auto ctor=cls.GetMethod(".ctor",0).cast<void>();
        static const auto deserialize=cls.GetMethod("Deserialize",2).cast<void>();
        if(!ctor.IsValid() || !deserialize.IsValid())return;
        auto* deserializer=cls.CreateNewInstance();if(!deserializer)return;
        Core::ManagedRuntime::Root root(deserializer);
        auto error=BNM::TryInvoke([&]{Core::Metadata::Bind(ctor,deserializer)();Core::Metadata::Bind(deserialize,deserializer)(group,authored);});
        rows=LegacyRows(component);
        static std::atomic<unsigned> traces{0};
        if(traces.fetch_add(1)<12)LOG_INFO("CustomComponents/Charge/AUTHORED_RESTORE: success=%d rows=%d",int(!error.IsValid() && rows && rows->size>0),rows?rows->size:-1);
    }
    inline bool Initialize(){
        auto cls=BNM::Class("PvZCards.Engine.Components","Charge");
        auto base=BNM::Class("PvZCards.Engine.Components","GrantableAbility");
        auto entity=BNM::Class("PvZCards.Engine","Entity");
        type=cls.GetMonoType();has=entity.GetMethod("HasComponent",1);
        get=entity.GetMethod("GetComponent",1);add=entity.GetMethod("GetOrAddComponent",1);
        return type && has.IsValid() && get.IsValid() && add.IsValid() && Core::ComponentLifecycle::Patch(cls,base) &&
            Systems::CustomFieldBridgeSystem::afterNativeProperties.Add(RestoreAuthoredCounters);
    }
    inline Component* Get(void* entity,bool create){
        if(!entity || !type)return nullptr;
        if(auto* existing=Engine::EntityAccess::Component(static_cast<Obj*>(entity),"Charge"))return static_cast<Component*>(existing);
        return create?static_cast<Component*>(Core::Metadata::Bind(add,entity)(type)):nullptr;
    }
    inline void* GetValue(void* entity,bool create){
        auto* component=Get(entity,create);if(!component)return nullptr;
        if(component->ChargeAmount)return component->ChargeAmount;
        // Migration preserves every legacy row, including duration/source and
        // zero/negative amounts. No runtime modifier is written back to Counters.
        auto* rows=LegacyRows(component);
        if(!rows)return nullptr;
        if(!create && rows->size==0)return nullptr;
        auto* instances=Core::Metadata::Bind(NumericAbility::instancesField,entity).Get();
        if(!instances || !Core::ManagedRuntime::writeBarrier)return nullptr;
        auto* value=static_cast<Obj*>(NumericAbility::NewValue());if(!value)return nullptr;
        Core::ManagedRuntime::Root root(value);
        for(int i=0;i<rows->size;++i){
            const auto row=rows->items->m_Items[i];
            if(!NumericAbility::Append(instances,value,Id,row.sourceId,row.duration,row.value,row.value)){
                Core::Metadata::Bind(NumericAbility::returnModifiers,value)(instances);
                LOG_ERR("CustomComponents/Charge: legacy migration failed");return nullptr;
            }
        }
        if(!component->Assign(value)){
            Core::Metadata::Bind(NumericAbility::returnModifiers,value)(instances);return nullptr;
        }
        return value;
    }
    // Presence, not positivity: zero and negative Charge override the roll.
    inline bool Active(void* value){return NumericAbility::HasModifiers(value);}
    inline bool Read(void* entity,int& amount){
        auto* component=Get(entity,false);if(!component)return false;
        // Read-only combat does not allocate a ModifiableInt or acquire a
        // modifier from the pool. A migrated (even empty) value is authoritative.
        if(auto* value=component->ChargeAmount){
            if(!Active(value))return false;
            amount=NumericAbility::calculate(value);return true;
        }
        auto* rows=LegacyRows(component);if(!rows || rows->size==0)return false;
        std::int64_t total=0;
        for(int i=0;i<rows->size;++i)total+=rows->items->m_Items[i].value;
        if(total<INT32_MIN || total>INT32_MAX)return false;
        amount=static_cast<int>(total);return true;
    }
}
