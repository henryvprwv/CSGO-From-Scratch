#pragma once

// Colours the game's own glow objects (CGlowObjectManager, glow_outline_effect.h).
// Call every frame from ClientMode::DoPostScreenSpaceEffects, before the game draws the glow.
class Glow
{
public:
	void OnPostScreenEffects();

private:
	void* Manager = nullptr;
	bool Searched = false;
};

Glow* GetGlow();
