#pragma once
struct Vector;

// CreateOrAggregate takes its definition in EDX but leaves its four stack
// arguments for the caller. It cannot be called as an ordinary __fastcall.
void* __cdecl CreateWeatherParticle(void* Function, void* Definition, const Vector* Position);
