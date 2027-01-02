#pragma once

#include <span>

struct optimized_datamap_t;

struct datamap_t
{
	void* dataDesc;
	int					dataNumFields;
	char const* dataClassName;
	datamap_t* baseMap;

	int					m_nPackedSize;
	optimized_datamap_t* m_pOptimizedDataMap;
};

template<typename T>
struct NativeVector //combination of CUtlMemory and CUtlVector
{
    T* memory;
    int allocationCount;
    int growSize;
    int size;
    T* debugElements;
};

struct datarun_t
{
	int m_nStartFlatField;
	int m_nEndFlatField;
	int m_nStartOffset[2];
	int m_nLength;
};

struct flattenedoffsets_t
{
	NativeVector<void>	m_Flattened;
	int	m_nPackedSize; // Contiguous memory to pack all of these together for TD_OFFSET_PACKED
	int	m_nPackedStartOffset;
};

struct datamapinfo_t
{
	// Flattened list, with FIELD_EMBEDDED, FTYPEDESC_PRIVATE, 
	//  and FTYPEDESC_OVERRIDE (overridden) fields removed
	flattenedoffsets_t m_Flat;
	NativeVector<datarun_t>	m_CopyRuns;
};

struct optimized_datamap_t
{
	// Optimized info for PC_NON_NETWORKED and PC_NETWORKED data
	datamapinfo_t	m_Info[2];
};

inline bool CopyPredictionData(datamap_t* DataMap, void* Player, std::span<std::byte> Buffer, bool Restore)
{
	if (!Player || !DataMap || DataMap->m_nPackedSize <= 0) return false;

	if (Buffer.size() < DataMap->m_nPackedSize) return false;

	for (const datamapinfo_t Info : DataMap->m_pOptimizedDataMap->m_Info) // validate
	{
		const auto Runs = Info.m_CopyRuns;

		if (Runs.size < 0 || Runs.size > Runs.allocationCount || Runs.size > 0 && !Runs.memory) return false;

		for (int i = 0; i < Runs.size; i++)
		{
			const datarun_t Run = Runs.memory[i];

			if (Run.m_nStartOffset[0] < 0 || Run.m_nStartOffset[1] < 0 || Run.m_nLength <= 0) return false;

			if (Run.m_nStartOffset[1] > DataMap->m_nPackedSize || Run.m_nLength > DataMap->m_nPackedSize - Run.m_nStartOffset[1]) return false;
		}
	}

	std::byte* PlayerBytes = static_cast<std::byte*>(Player);

	for (datamapinfo_t Info : DataMap->m_pOptimizedDataMap->m_Info) // backup/restore
	{ 
		const auto Runs = Info.m_CopyRuns;

		for (int i = 0; i < Runs.size; ++i)
		{
			datarun_t Run = Runs.memory[i];

			std::byte* PlayerField = PlayerBytes + Run.m_nStartOffset[0];
			std::byte* SavedField = Buffer.data() + Run.m_nStartOffset[1];

			if (Restore)
				std::memcpy(PlayerField, SavedField, Run.m_nLength);
			else
				std::memcpy(SavedField, PlayerField, Run.m_nLength);
		}
	}

	return true;
}