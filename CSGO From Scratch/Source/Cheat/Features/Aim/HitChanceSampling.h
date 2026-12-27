#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace HitChanceSampling
{
	inline constexpr int NativeCount = 128;
	inline constexpr int SeedCount = 256;

	struct Sample
	{
		float InaccuracyRadius, SpreadRadius;
		float InaccuracyX, InaccuracyY;
		float SpreadX, SpreadY;
	};

	inline int RequiredHits(int Count, int Percent)
	{
		return (Count * std::clamp(Percent, 0, 100) + 99) / 100;
	}

	inline Sample SampleForSeed(int Index)
	{
		// Source's per-shot uniform stream, kept local so it cannot change the game's RNG state.
		constexpr std::int64_t Modulus = 2147483647;
		std::int64_t State = Index + 1;
		const auto Advance = [&] { return static_cast<int>(State = State * 16807 % Modulus); };
		std::array<int, 32> Shuffle{};
		for (int I = 39; I >= 0; --I)
		{
			const int Next = Advance();
			if (I < 32) Shuffle[I] = Next;
		}
		int Value = Shuffle[0];
		const auto Draw = [&]
		{
			int& Slot = Shuffle[Value >> 26];
			Value = Slot;
			Slot = Advance();
			return std::min(static_cast<float>(static_cast<double>(Value) / Modulus), 0.99999988f);
		};

		constexpr float Turn = 2.f * std::numbers::pi_v<float>;
		const float InaccuracyRadius = Draw();
		const float InaccuracyAngle = Draw() * Turn;
		const float SpreadRadius = Draw();
		const float SpreadAngle = Draw() * Turn;
		return {
			InaccuracyRadius, SpreadRadius,
			std::cos(InaccuracyAngle), std::sin(InaccuracyAngle),
			std::cos(SpreadAngle), std::sin(SpreadAngle)
		};
	}

	inline const std::array<Sample, SeedCount>& Samples()
	{
		static const auto Table = []
		{
			// Native full-shot sample indices. Extra samples use the remaining distinct seeds.
			constexpr std::array<int, NativeCount> NativeOrder{
				2,13,34,35,40,72,79,85,87,106,107,109,111,112,115,124,
				130,139,147,155,163,167,171,196,206,209,215,231,244,250,11,14,
				16,32,37,83,88,89,108,120,121,127,137,141,148,185,222,224,
				240,246,39,86,113,118,134,142,192,214,219,223,238,242,251,253,
				254,116,168,173,189,200,202,204,213,221,232,237,245,26,27,42,
				67,100,110,153,179,188,207,216,17,31,75,76,128,158,199,249,
				252,5,19,38,68,133,183,225,33,69,92,119,140,146,194,248,
				7,20,96,135,150,230,29,126,182,184,205,243,59,114,149,157
			};
			std::array<Sample, SeedCount> Result{};
			std::array<bool, SeedCount> Included{};
			int Count = 0;
			for (const int Seed : NativeOrder)
			{
				Result[Count++] = SampleForSeed(Seed);
				Included[Seed] = true;
			}
			for (int Seed = 0; Seed < SeedCount; ++Seed)
				if (!Included[Seed]) Result[Count++] = SampleForSeed(Seed);
			return Result;
		}();
		return Table;
	}
}
