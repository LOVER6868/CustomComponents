#pragma once
#include <BNM/Class.hpp>
#include "core/HookRegistry.hpp"
#include "log.h"

namespace CustomComponents::Presentation::BlockMeter {
// Native unboxed PvZCards.Game.BlockMeterCharge layout (two int32 fields).
struct ChargeRecord { int meterValue; int chargeAmount; };
static_assert(sizeof(ChargeRecord)==8);
inline bool(*originalCharged)(const ChargeRecord*,const void*)=nullptr;
inline bool Charged(const ChargeRecord* record,const void* method){
    // Stock tests >0. A negative charge is also a meter change, and the
    // native fill animation consumes the absolute recorded meter value.
    if(record && record->chargeAmount<0){
        LOG_INFO("CustomComponents/Charge/PRESENTATION: meter=%d amount=%d",record->meterValue,record->chargeAmount);
        return true;
    }
    return originalCharged(record,method);
}
inline bool Initialize(){
    return Core::Hooks::Install(BNM::Class("PvZCards.Game","BlockMeterCharge").GetMethod("ChargedTheMeter",0),Charged,originalCharged);
}
}
