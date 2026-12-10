#pragma once
#include <BNM/ClassesManagement.hpp>
#include "core/NativeConstruction.hpp"
namespace CustomComponents::Components {
// The stock death event occurs in limbo; this event requires actual pile entry.
struct EnteredDiscardPileFromPlayTrigger : BNM::IL2CPP::Il2CppObject {
    BNM_CustomClass(EnteredDiscardPileFromPlayTrigger,
        BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","EnteredDiscardPileFromPlayTrigger","EngineLib.dll").Build(),
        BNM::CompileTimeClassBuilder("PvZCards.Engine.Components","MarkerComponent","EngineLib.dll").Build(),{},
        BNM::CompileTimeClassBuilder("PvZCards.Engine","Trigger","EngineLib.dll").Build());
    void Construct(){Core::NativeConstruction::Base(this);}
    BNM_CustomMethod(Construct,false,BNM::Defaults::Get<void>(),".ctor");
};
}
