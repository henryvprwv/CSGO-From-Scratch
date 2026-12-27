#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <vector>

class IMaterial;

// Night mode and friends: colour / opacity of the map's materials.
//
// Every material belongs to a texture group (IMaterial::GetTextureGroupName). The map itself is
// "World textures", crates and other props are "StaticProp textures", the sky "SkyBox textures".
// IMaterial::ColorModulate / AlphaModulate multiply what they draw, so a dark colour makes it night.
// The materials are walked when a setting changes or the map's material count changes, and put back
// when the feature is turned off.
class WorldVisuals
{
public:
	void OnRenderStart();   // FRAME_RENDER_START
	void Shutdown();        // put every material back
	void SetSkyboxSelection(const std::string& Name);
	bool IsSkyboxUnavailable() const { return SkyboxUnavailable.load(); }

private:
	struct Touched
	{
		IMaterial* Material = nullptr;
		float OriginalColor[3] = { 1.f, 1.f, 1.f };
		float OriginalAlpha = 1.f;
		bool ChangedAlpha = false;
		bool SetTranslucent = false;   // we turned the translucent flag on, so we turn it off again
	};

	void Apply(bool PreserveSkyColor);
	void Restore();
	bool UpdateSkybox();
	void RestoreSkybox();

	std::vector<Touched> Modified;
	unsigned int LastSignature = 0;
	int LastCount = -1;
	bool LastPreservedSkyColor = false;
	std::string LevelName;

	// The menu publishes its selection from Present. The engine applies it at render start.
	std::mutex SkyboxSelectionLock;
	std::string RequestedSkybox;
	std::string CheckedSkybox;
	bool SkyboxAvailable = false;
	std::atomic<bool> SkyboxUnavailable = false;
	std::string OriginalSkybox;
	std::string AppliedSkybox;
};

WorldVisuals* GetWorldVisuals();
