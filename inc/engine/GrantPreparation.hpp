#pragma once
#include <BNM/Class.hpp>
namespace CustomComponents::Engine::GrantPreparation {
using Obj=BNM::IL2CPP::Il2CppObject;
inline bool(*prepare)(Obj* model,Obj* effect)=nullptr;
}
