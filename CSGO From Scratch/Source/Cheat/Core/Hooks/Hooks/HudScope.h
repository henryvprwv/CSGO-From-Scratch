#pragma once

// CHudScope::Paint (client.dll, cs_hud_scope.cpp): draws the sniper scope overlay (black bars,
// lens dust, arcs, blur lines) with vgui surface calls. No symbols, so it is found by its opening
// bytes; checked against the running game: one match, it is in CHudScope's vtable and it calls
// ISurface 15 / 16 / 38 / 106 (DrawSetColor, DrawFilledRect, DrawSetTexture, DrawTexturedPolygon).
inline constexpr const char* HudScopePaintPattern = "55 8B EC 83 E4 F8 83 EC 78 56 89 4C 24 14 8B 4D 04 57 E8 ? ? ? ? 8B 3D ? ? ? ? 85 FF 0F 84";

using HudScopePaintFn = void(__thiscall*)(void*);
inline HudScopePaintFn HudScopePaintOriginal = nullptr;
void __fastcall HudScopePaintHook(void* This, void* Edx);
