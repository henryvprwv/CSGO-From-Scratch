#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

struct IDirect3DDevice9;

// Reads the game's own files (its VPK archives) so the menu can show the same preview images the game's
// inventory shows, and so lists like the agent models come from the game and not from a built-in table.
//
//   - Start() reads the directory of csgo/pak01_dir.vpk on a background thread and keeps the entries of
//     the folders we need (weapon / skin / glove / agent images and the agent models)
//   - Texture() hands out a preview (0 while it is still loading); a worker thread reads the PNG out of the
//     archive, decodes it and halves its size, and Pump() uploads it to the GPU on the render thread
//   - at most a few hundred previews are kept, the ones not drawn for a while are dropped
namespace GameAssets
{
	void Start();
	bool Ready();
	bool Failed();                                   // the VPK could not be read
	bool Has(const std::string& Path);               // file exists inside the game's archives
	std::vector<std::string> List(const std::string& Prefix, const std::string& Suffix);
	inline constexpr std::string_view SkyboxFaces[] = { "rt", "bk", "lf", "ft", "up", "dn" };
	bool IsSkyboxName(std::string_view Name);
	std::vector<std::string> Skyboxes();

	// ImTextureID of the image, 0 while it loads or when it is missing
	std::uint64_t Texture(const std::string& Path);

	// an SVG from the archive (the equipment icons), drawn white at Height pixels; tint it when drawing
	std::uint64_t Icon(const std::string& Path, int Height);

	void Pump(IDirect3DDevice9* Device);             // once per frame, on the render thread
	void ReleaseTextures();                          // device reset: default-pool textures must go
	void Shutdown();
}
