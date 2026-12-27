#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

// Selection policy kept independent of engine state so record coverage and hit-chance
// fallback can be checked with synthetic histories. Records are stored newest first.
namespace RecordSelection
{
	template <typename History, typename IsEligible>
	auto Collect(const History& Records, bool UseHistory, IsEligible&& Eligible)
	{
		std::vector<const typename History::value_type*> Result;
		Result.reserve(UseHistory ? Records.size() : std::min(Records.size(), std::size_t{ 1 }));
		for (const auto& Record : Records)
		{
			if (Eligible(Record)) Result.push_back(&Record);
			if (!UseHistory) break;
		}
		return Result;
	}

	// Each shot owns its point result and refers to the record used to scan it.
	template <typename Shot>
	void Rank(std::vector<Shot>& Shots)
	{
		std::stable_sort(Shots.begin(), Shots.end(), [](const Shot& A, const Shot& B)
		{
			if (A.Point.Score != B.Point.Score) return A.Point.Score > B.Point.Score;
			return A.Record->SimulationTime > B.Record->SimulationTime;
		});
	}

	// Targets arrive in the requested priority order; each target's shots are ranked.
	// A rejected record must not prevent another record (or target) from being tried.
	template <typename Shot, typename CanHit, typename PrepareTarget>
	const Shot* Select(const std::vector<std::vector<Shot>>& Targets, bool MostDamage, CanHit&& Accept,
		PrepareTarget&& Prepare)
	{
		const Shot* Best = nullptr;
		for (std::size_t N = 0; N < Targets.size(); ++N)
		{
			// Damage scans may be expensive. Prepare a lower-priority target only
			// when selection reaches it, and let the caller cache that work.
			Prepare(N);
			const auto& Shots = Targets[N];
			if (Best && std::none_of(Shots.begin(), Shots.end(), [&](const Shot& S) { return S.Point.Damage > Best->Point.Damage; }))
				continue;
			const auto It = std::find_if(Shots.begin(), Shots.end(), Accept);
			if (It == Shots.end()) continue;
			if (!Best || It->Point.Damage > Best->Point.Damage) Best = &*It;
			if (!MostDamage) break;
		}
		return Best;
	}

	template <typename Shot, typename CanHit>
	const Shot* Select(const std::vector<std::vector<Shot>>& Targets, bool MostDamage, CanHit&& Accept)
	{
		return Select(Targets, MostDamage, Accept, [](std::size_t) {});
	}
}
