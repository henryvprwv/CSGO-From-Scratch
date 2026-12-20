#pragma once

#include <vector>

class IMaterial;

// Night mode and friends: colour / opacity of the map's materials.
//
// Every material belongs to a texture group (IMaterial::GetTextureGroupName). The map itself is
// "World textures", crates and other props are "StaticProp textures", the sky "SkyBox textures".
// IMaterial::ColorModulate / AlphaModulate multiply what they draw, so a dark colour makes it night.
// The materials are walked when a setting changes or the map's material count changes, and put back
// to white / opaque when the feature is turned off.
class WorldVisuals
{
public:
	void OnRenderStart();   // FRAME_RENDER_START
	void Shutdown();        // put every material back

private:
	struct Touched
	{
		IMaterial* Material = nullptr;
		bool SetTranslucent = false;   // we turned the translucent flag on, so we turn it off again
	};

	void Apply(bool Active);
	void Restore();

	std::vector<Touched> Modified;
	unsigned int LastSignature = 0;
	int LastCount = -1;
	bool WasInGame = false;
};

WorldVisuals* GetWorldVisuals();
