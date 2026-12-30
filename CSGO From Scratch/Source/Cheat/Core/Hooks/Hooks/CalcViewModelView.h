#pragma once

class CEntity;
class Vector;

using CalcViewModelView = void(__thiscall*)(void*, CEntity*, Vector&, Vector&);
inline CalcViewModelView CalcVMVHookOriginal = nullptr;

void __fastcall CalcVMVHook(void* This, void* EDX, CEntity* Owner, Vector& EyePosition, Vector& EyeAngles);