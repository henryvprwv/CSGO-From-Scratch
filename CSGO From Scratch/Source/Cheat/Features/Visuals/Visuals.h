#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

class CEntity;

class Visuals
{
public:
	void OnPaintTraverse();

	// on the render thread (Present): the parts drawn with ImGui (weapon icons, bomb)
	void Draw();

	// icon name of a weapon in materials/panorama/images/icons/equipment/ (nullptr if there is none)
	static const char* WeaponIcon(int ItemDefinitionIndex);

private:
	void ESP();
	void ScanWorldItems(CEntity& Local);
	void BombESP();

	// PaintTraverse fills Building, then hands it to Draw as Ready
	struct Icon { std::string Path; float X, Y, H; std::uint32_t Colour; bool Centre; };
	struct Text { std::string Str; float X, Y; std::uint32_t Colour; bool Centre; };
	struct BombPanel
	{
		bool Show = false;
		int Site = 0;
		float Left = 0.f, Length = 40.f;
		bool Defusing = false, InTime = false;
		float DefuseLeft = 0.f, DefuseLength = 10.f;
		bool HasDamage = false, Lethal = false;
		int Damage = 0;
		std::uint32_t Colour = 0;
	};
	struct Frame
	{
		std::vector<Icon> Icons;
		std::vector<Text> Texts;
		BombPanel Bomb;
	};
	Frame Building, Ready;
	std::mutex ReadyLock;

	// found once a frame by ScanWorldItems
	CEntity* Planted = nullptr;
	CEntity* Dropped = nullptr;
	int CarrierIndex = 0;
};

Visuals* GetVisuals();
