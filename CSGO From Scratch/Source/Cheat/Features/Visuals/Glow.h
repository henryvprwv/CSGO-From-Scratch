#pragma once

#include <unordered_map>

class IGameEvent;
struct ModelRenderInfo_t;

// Colours the game's own glow objects (CGlowObjectManager, glow_outline_effect.h).
// Call every frame from ClientMode::DoPostScreenSpaceEffects, before the game draws the glow.
class Glow
{
public:
	void OnPostScreenEffects();
	void OnGameEvent(const IGameEvent& Event);
	float DamageFlashAlpha(const ModelRenderInfo_t& Info) const;

private:
	struct DamageFlash
	{
		int UserId;
		float Time;
	};

	std::unordered_map<int, DamageFlash> DamageFlashes;
	void* Manager = nullptr;
	bool Searched = false;
};

Glow* GetGlow();
