#pragma once

using InThidPerson = int(__thiscall*)(int);
inline InThidPerson InThidPersonOriginal = nullptr;

int __stdcall InThidPersonHook(int Slot = -1);