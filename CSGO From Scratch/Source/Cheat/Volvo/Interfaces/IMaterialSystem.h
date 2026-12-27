#pragma once

#include <Utility/Memory/Memory.h>

// public/materialsystem/imaterialvar.h, imaterial.h, imaterialsystem.h (vtable indices counted from the 2019 headers)

class ITexture
{
public:
	// public/materialsystem/itexture.h
	bool IsError() noexcept { return GetMemory()->Call<bool>(this, 15); }
};

class IMaterialVar
{
public:
	ITexture* GetTextureValue() noexcept { return GetMemory()->Call<ITexture*>(this, 0); }
	bool IsDefined() noexcept { return GetMemory()->Call<bool>(this, 18); }

	// MSVC puts overloaded virtuals in reverse order: index 11 is SetVecValue(float, float, float)
	void SetVecValue(float X, float Y, float Z) noexcept
	{
		GetMemory()->Call<void>(this, 11, X, Y, Z);
	}
};

enum MaterialVarFlags : int
{
	MATERIAL_VAR_NO_DRAW = (1 << 2),
	MATERIAL_VAR_TRANSLUCENT = (1 << 21),
	MATERIAL_VAR_IGNOREZ = (1 << 15),
	MATERIAL_VAR_WIREFRAME = (1 << 28),
};

class IMaterial
{
public:
	const char* GetName() noexcept
	{
		return GetMemory()->Call<const char*>(this, 0);
	}

	const char* GetTextureGroupName() noexcept
	{
		return GetMemory()->Call<const char*>(this, 1);
	}

	bool GetMaterialVarFlag(MaterialVarFlags Flag) noexcept
	{
		return GetMemory()->Call<bool>(this, 30, Flag);
	}

	// nullptr-safe: returns nullptr when the material has no such variable
	IMaterialVar* FindVar(const char* Name) noexcept
	{
		bool Found = false;
		auto Var = GetMemory()->Call<IMaterialVar*>(this, 11, Name, &Found, false);
		return Found ? Var : nullptr;
	}

	void IncrementReferenceCount() noexcept
	{
		GetMemory()->Call<void>(this, 12);
	}

	void AlphaModulate(float Alpha) noexcept
	{
		GetMemory()->Call<void>(this, 27, Alpha);
	}

	void ColorModulate(float R, float G, float B) noexcept
	{
		GetMemory()->Call<void>(this, 28, R, G, B);
	}

	void SetMaterialVarFlag(MaterialVarFlags Flag, bool On) noexcept
	{
		GetMemory()->Call<void>(this, 29, Flag, On);
	}

	bool IsErrorMaterial() noexcept
	{
		return GetMemory()->Call<bool>(this, 42);
	}

	float GetAlphaModulation() noexcept
	{
		return GetMemory()->Call<float>(this, 44);
	}

	void GetColorModulation(float (&Color)[3]) noexcept
	{
		GetMemory()->Call<void>(this, 45, &Color[0], &Color[1], &Color[2]);
	}
};

class IMaterialSystem
{
public:
	// imaterialsystem.h: FindMaterial (84), IsMaterialLoaded, FirstMaterial, NextMaterial, InvalidMaterial, GetMaterial, GetNumMaterials
	unsigned short FirstMaterial() noexcept { return GetMemory()->Call<unsigned short>(this, 86); }
	unsigned short NextMaterial(unsigned short Handle) noexcept { return GetMemory()->Call<unsigned short>(this, 87, Handle); }
	unsigned short InvalidMaterial() noexcept { return GetMemory()->Call<unsigned short>(this, 88); }
	IMaterial* GetMaterial(unsigned short Handle) noexcept { return GetMemory()->Call<IMaterial*>(this, 89, Handle); }
	int GetNumMaterials() noexcept { return GetMemory()->Call<int>(this, 90); }

	// 80 inside the class + the IAppSystem base methods in the live game
	IMaterial* FindMaterial(const char* Name, const char* TextureGroup = nullptr, bool Complain = true, const char* ComplainPrefix = nullptr) noexcept
	{
		return GetMemory()->Call<IMaterial*>(this, 84, Name, TextureGroup, Complain, ComplainPrefix);
	}
};
