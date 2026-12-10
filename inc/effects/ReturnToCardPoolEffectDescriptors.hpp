#pragma once
#include "core/ComponentLifecycle.hpp"
#include "core/CustomFieldBridgeSystem.hpp"
#include "core/NativeConstruction.hpp"
#include "core/ManagedPool.hpp"
#include "effects/ReturnFromDiscardPileEffectDescriptor.hpp"
namespace CustomComponents::Components::ReturnToCardPool {
using Obj=BNM::IL2CPP::Il2CppObject;
using Str=BNM::Structures::Mono::String;
inline constexpr int Hand=100,Superpower=101;
inline Obj* Runtime(Obj* instances,int marker){
    auto* value=Core::ManagedPool::Acquire(instances,BNM::Class("PvZCards.Engine.Effects","ReturnCardToPlayersDeckEffect"));
    auto position=BNM::Class("PvZCards.Engine.Effects","ReturnCardToPlayersDeckEffect").GetField("DeckPosition").cast<int>();
    if(!value || !position.IsValid()){if(value)Core::ManagedPool::Return(instances,value);return nullptr;}
    position[value].Set(marker);return value;
}
struct ReturnFromHandToDeckEffectDescriptor:Obj {
    Str* OnSuccessTrigger=nullptr;
    BNM_CustomClass(ReturnFromHandToDeckEffectDescriptor,BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","ReturnFromHandToDeckEffectDescriptor","EngineLib.dll").Build(),BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","ReturnCardToPlayersDeckEffectDescriptor","EngineLib.dll").Build(),{});
    BNM_CustomField(OnSuccessTrigger,BNM::Defaults::Get<Str*>(),"OnSuccessTrigger");
    void Set(Str* value){if(Core::ManagedRuntime::writeBarrier)Core::ManagedRuntime::writeBarrier(this,reinterpret_cast<void**>(&OnSuccessTrigger),value);else OnSuccessTrigger=value;}
    void Construct(){Core::NativeConstruction::Base(this);Set(nullptr);}
    void DeepCopyFrom(Obj* source,Obj*){Set(source?reinterpret_cast<ReturnFromHandToDeckEffectDescriptor*>(source)->OnSuccessTrigger:nullptr);}
    void HandleReturnToPool(Obj*){Set(nullptr);}
    Obj* ToEffect(Obj* instances,Obj*){return Runtime(instances,Hand);}
    BNM_CustomMethod(Construct,false,BNM::Defaults::Get<void>(),".ctor");
    BNM_CustomMethod(DeepCopyFrom,false,BNM::Defaults::Get<void>(),"DeepCopyFrom",BNM::Defaults::Get<Obj*>(),BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build());
    BNM_CustomMethod(HandleReturnToPool,false,BNM::Defaults::Get<void>(),"HandleReturnToPool",BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build());
    BNM_CustomMethod(ToEffect,false,BNM::CompileTimeClassBuilder("PvZCards.Engine","Effect","EngineLib.dll").Build(),"ToEffect",BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build(),BNM::CompileTimeClassBuilder("PvZCards.Engine","Entity","EngineLib.dll").Build());
};
struct MoveCardToSuperpowerEffectDescriptor:Obj {
    BNM_CustomClass(MoveCardToSuperpowerEffectDescriptor,BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","MoveCardToSuperpowerEffectDescriptor","EngineLib.dll").Build(),BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","ReturnCardToPlayersDeckEffectDescriptor","EngineLib.dll").Build(),{});
    void Construct(){Core::NativeConstruction::Base(this);}
    Obj* ToEffect(Obj* instances,Obj*){return Runtime(instances,Superpower);}
    BNM_CustomMethod(Construct,false,BNM::Defaults::Get<void>(),".ctor");
    BNM_CustomMethod(ToEffect,false,BNM::CompileTimeClassBuilder("PvZCards.Engine","Effect","EngineLib.dll").Build(),"ToEffect",BNM::CompileTimeClassBuilder("PvZCards.Engine","InstanceManager","EngineLib.dll").Build(),BNM::CompileTimeClassBuilder("PvZCards.Engine","Entity","EngineLib.dll").Build());
};
inline bool Initialize(){
    auto base=BNM::Class("PvZCards.Engine.Components","ReturnCardToPlayersDeckEffectDescriptor");
    auto iface=BNM::Class("PvZCards.Engine.Components","EffectDescriptor");
    auto hand=BNM::Class("PvZCards.Engine.Components","ReturnFromHandToDeckEffectDescriptor");
    auto powers=BNM::Class("PvZCards.Engine.Components","MoveCardToSuperpowerEffectDescriptor");
    namespace B=Systems::CustomFieldBridgeSystem;
    return Core::ComponentLifecycle::Patch(hand,base) && Core::ComponentLifecycle::PatchVirtual(hand,base,iface,"ToEffect",2) && Core::ComponentLifecycle::PatchVirtual(powers,base,iface,"ToEffect",2) && B::Register("PvZCards.Engine.Components","ReturnFromHandToDeckEffectDescriptor","PvZCards.Engine.Components","ReturnCardToPlayersDeckEffectDescriptor",{{"OnSuccessTrigger",B::FieldKind::String}},false);
}
}
