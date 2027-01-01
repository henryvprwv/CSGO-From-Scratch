#pragma once

class CEntity;
class Vector;

using CalcViewModelView = void(__thiscall*)(void*, CEntity*, Vector&, Vector&);
inline CalcViewModelView CalcVMVOriginal = nullptr;

void __fastcall CalcVMVHook(void* This, void* EDX, CEntity* Owner, Vector& EyePosition, Vector& EyeAngles);