#include "GameAssets.h"
#include "Svg.h"
#include <cstdlib>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <d3d9.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>

namespace
{
	// ------------------------------------------------------------------------------------------
	// inflate (RFC 1951), written after zlib's puff.c

	struct Huffman
	{
		short Count[16];
		short Symbol[288];
	};

	struct Stream
	{
		const std::uint8_t* In;
		size_t InLen;
		size_t InPos;
		std::uint32_t BitBuf;
		int BitCnt;
		std::uint8_t* Out;
		size_t OutLen;
		size_t OutPos;
		bool Error;
	};

	int Bits(Stream& S, int Need)
	{
		std::uint32_t Value = S.BitBuf;
		while (S.BitCnt < Need)
		{
			if (S.InPos >= S.InLen)
			{
				S.Error = true;
				return 0;
			}
			Value |= static_cast<std::uint32_t>(S.In[S.InPos++]) << S.BitCnt;
			S.BitCnt += 8;
		}

		S.BitBuf = Value >> Need;
		S.BitCnt -= Need;
		return static_cast<int>(Value & ((1u << Need) - 1));
	}

	int Decode(Stream& S, const Huffman& H)
	{
		int Code = 0, First = 0, Index = 0;
		for (int Len = 1; Len <= 15; ++Len)
		{
			Code |= Bits(S, 1);
			if (S.Error) return -1;
			const int Count = H.Count[Len];
			if (Code - Count < First) return H.Symbol[Index + (Code - First)];
			Index += Count;
			First += Count;
			First <<= 1;
			Code <<= 1;
		}
		return -1;
	}

	int Construct(Huffman& H, const short* Length, int N)
	{
		for (int Len = 0; Len <= 15; ++Len) H.Count[Len] = 0;
		for (int Sym = 0; Sym < N; ++Sym) ++H.Count[Length[Sym]];
		if (H.Count[0] == N) return 0;

		int Left = 1;
		for (int Len = 1; Len <= 15; ++Len)
		{
			Left <<= 1;
			Left -= H.Count[Len];
			if (Left < 0) return Left;
		}

		short Offs[16];
		Offs[1] = 0;
		for (int Len = 1; Len < 15; ++Len) Offs[Len + 1] = Offs[Len] + H.Count[Len];
		for (int Sym = 0; Sym < N; ++Sym)
			if (Length[Sym] != 0) H.Symbol[Offs[Length[Sym]]++] = static_cast<short>(Sym);
		return Left;
	}

	bool Codes(Stream& S, const Huffman& Lit, const Huffman& Dist)
	{
		static const short Lens[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
		static const short LExt[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
		static const short Dists[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
		static const short DExt[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };

		for (;;)
		{
			int Symbol = Decode(S, Lit);
			if (Symbol < 0 || S.Error) return false;

			if (Symbol < 256)
			{
				if (S.OutPos >= S.OutLen) return false;
				S.Out[S.OutPos++] = static_cast<std::uint8_t>(Symbol);
			}
			else if (Symbol == 256)
				return true;
			else
			{
				Symbol -= 257;
				if (Symbol >= 29) return false;
				const int Len = Lens[Symbol] + Bits(S, LExt[Symbol]);

				const int DSym = Decode(S, Dist);
				if (DSym < 0 || DSym >= 30 || S.Error) return false;
				const size_t Back = static_cast<size_t>(Dists[DSym] + Bits(S, DExt[DSym]));
				if (S.Error || Back > S.OutPos || S.OutPos + Len > S.OutLen) return false;

				for (int I = 0; I < Len; ++I, ++S.OutPos) S.Out[S.OutPos] = S.Out[S.OutPos - Back];
			}
		}
	}

	bool Stored(Stream& S)
	{
		S.BitBuf = 0;
		S.BitCnt = 0;
		if (S.InPos + 4 > S.InLen) return false;
		const unsigned Len = S.In[S.InPos] | (S.In[S.InPos + 1] << 8);
		const unsigned NLen = S.In[S.InPos + 2] | (S.In[S.InPos + 3] << 8);
		S.InPos += 4;
		if (Len != (~NLen & 0xFFFF)) return false;
		if (S.InPos + Len > S.InLen || S.OutPos + Len > S.OutLen) return false;
		std::memcpy(S.Out + S.OutPos, S.In + S.InPos, Len);
		S.InPos += Len;
		S.OutPos += Len;
		return true;
	}

	bool Fixed(Stream& S)
	{
		static bool Built = false;
		static Huffman Lit, Dist;
		if (!Built)
		{
			short Lengths[288];
			int Sym = 0;
			for (; Sym < 144; ++Sym) Lengths[Sym] = 8;
			for (; Sym < 256; ++Sym) Lengths[Sym] = 9;
			for (; Sym < 280; ++Sym) Lengths[Sym] = 7;
			for (; Sym < 288; ++Sym) Lengths[Sym] = 8;
			Construct(Lit, Lengths, 288);
			for (Sym = 0; Sym < 30; ++Sym) Lengths[Sym] = 5;
			Construct(Dist, Lengths, 30);
			Built = true;
		}
		return Codes(S, Lit, Dist);
	}

	bool Dynamic(Stream& S)
	{
		static const short Order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

		const int NLen = Bits(S, 5) + 257;
		const int NDist = Bits(S, 5) + 1;
		const int NCode = Bits(S, 4) + 4;
		if (S.Error || NLen > 286 || NDist > 30) return false;

		short Lengths[320];
		int Index = 0;
		for (; Index < NCode; ++Index) Lengths[Order[Index]] = static_cast<short>(Bits(S, 3));
		for (; Index < 19; ++Index) Lengths[Order[Index]] = 0;
		if (S.Error) return false;

		Huffman LenCode, Lit, Dist;
		if (Construct(LenCode, Lengths, 19) != 0) return false;

		Index = 0;
		while (Index < NLen + NDist)
		{
			int Symbol = Decode(S, LenCode);
			if (Symbol < 0 || S.Error) return false;

			if (Symbol < 16)
				Lengths[Index++] = static_cast<short>(Symbol);
			else
			{
				int Len = 0, Repeat;
				if (Symbol == 16)
				{
					if (Index == 0) return false;
					Len = Lengths[Index - 1];
					Repeat = 3 + Bits(S, 2);
				}
				else if (Symbol == 17)
					Repeat = 3 + Bits(S, 3);
				else
					Repeat = 11 + Bits(S, 7);

				if (S.Error || Index + Repeat > NLen + NDist) return false;
				while (Repeat--) Lengths[Index++] = static_cast<short>(Len);
			}
		}

		if (Lengths[256] == 0) return false;
		if (Construct(Lit, Lengths, NLen) < 0) return false;
		if (Construct(Dist, Lengths + NLen, NDist) < 0) return false;
		return Codes(S, Lit, Dist);
	}

	// raw deflate data -> Out (exactly OutLen bytes expected)
	bool Inflate(const std::uint8_t* In, size_t InLen, std::uint8_t* Out, size_t OutLen)
	{
		Stream S{ In, InLen, 0, 0, 0, Out, OutLen, 0, false };

		int Last;
		do
		{
			Last = Bits(S, 1);
			const int Type = Bits(S, 2);
			if (S.Error) return false;

			bool Ok = false;
			switch (Type)
			{
			case 0: Ok = Stored(S); break;
			case 1: Ok = Fixed(S); break;
			case 2: Ok = Dynamic(S); break;
			default: return false;
			}
			if (!Ok) return false;
		} while (!Last);

		return S.OutPos == OutLen;
	}

	// ------------------------------------------------------------------------------------------
	// PNG (8 bit RGB / RGBA, not interlaced: what the game's preview images are)

	std::uint32_t BE32(const std::uint8_t* P) { return (static_cast<std::uint32_t>(P[0]) << 24) | (P[1] << 16) | (P[2] << 8) | P[3]; }

	struct Image
	{
		int W = 0, H = 0;
		std::vector<std::uint8_t> Bgra;
	};

	bool DecodePng(const std::vector<std::uint8_t>& File, Image& Result)
	{
		static const std::uint8_t Signature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
		if (File.size() < 33 || std::memcmp(File.data(), Signature, 8) != 0) return false;

		int Width = 0, Height = 0, ColorType = 0;
		std::vector<std::uint8_t> Packed;

		size_t Pos = 8;
		while (Pos + 12 <= File.size())
		{
			const std::uint32_t Len = BE32(&File[Pos]);
			const char* Type = reinterpret_cast<const char*>(&File[Pos + 4]);
			if (Pos + 12 + Len > File.size()) return false;
			const std::uint8_t* Data = &File[Pos + 8];

			if (std::memcmp(Type, "IHDR", 4) == 0 && Len >= 13)
			{
				Width = static_cast<int>(BE32(Data));
				Height = static_cast<int>(BE32(Data + 4));
				ColorType = Data[9];
				if (Data[8] != 8 || Data[12] != 0 || (ColorType != 6 && ColorType != 2)) return false;
			}
			else if (std::memcmp(Type, "IDAT", 4) == 0)
				Packed.insert(Packed.end(), Data, Data + Len);
			else if (std::memcmp(Type, "IEND", 4) == 0)
				break;

			Pos += 12 + Len;
		}

		if (Width <= 0 || Height <= 0 || Width > 4096 || Height > 4096 || Packed.size() < 6) return false;

		const int Bpp = ColorType == 6 ? 4 : 3;
		const size_t Stride = static_cast<size_t>(Width) * Bpp;
		std::vector<std::uint8_t> Raw((Stride + 1) * Height);
		if (!Inflate(Packed.data() + 2, Packed.size() - 2, Raw.data(), Raw.size())) return false;   // 2 bytes zlib header

		// undo the row filters, in place
		std::vector<std::uint8_t> Pixels(Stride * Height);
		for (int Y = 0; Y < Height; ++Y)
		{
			const std::uint8_t Filter = Raw[Y * (Stride + 1)];
			const std::uint8_t* Src = &Raw[Y * (Stride + 1) + 1];
			std::uint8_t* Dst = &Pixels[Y * Stride];
			const std::uint8_t* Up = Y ? &Pixels[(Y - 1) * Stride] : nullptr;

			for (size_t X = 0; X < Stride; ++X)
			{
				const int A = X >= static_cast<size_t>(Bpp) ? Dst[X - Bpp] : 0;
				const int B = Up ? Up[X] : 0;
				const int C = (Up && X >= static_cast<size_t>(Bpp)) ? Up[X - Bpp] : 0;

				int Value = Src[X];
				switch (Filter)
				{
				case 1: Value += A; break;
				case 2: Value += B; break;
				case 3: Value += (A + B) / 2; break;
				case 4:
				{
					const int P = A + B - C;
					const int PA = std::abs(P - A), PB = std::abs(P - B), PC = std::abs(P - C);
					Value += (PA <= PB && PA <= PC) ? A : (PB <= PC ? B : C);
					break;
				}
				case 0: break;
				default: return false;
				}
				Dst[X] = static_cast<std::uint8_t>(Value);
			}
		}

		// half size when it is big: 512x384 previews become 256x192 (a quarter of the memory)
		const bool Half = Width >= 384;
		const int OutW = Half ? Width / 2 : Width;
		const int OutH = Half ? Height / 2 : Height;
		Result.W = OutW;
		Result.H = OutH;
		Result.Bgra.resize(static_cast<size_t>(OutW) * OutH * 4);

		auto Pixel = [&](int X, int Y, int& R, int& G, int& B, int& A)
		{
			const std::uint8_t* P = &Pixels[Y * Stride + static_cast<size_t>(X) * Bpp];
			R = P[0]; G = P[1]; B = P[2]; A = Bpp == 4 ? P[3] : 255;
		};

		for (int Y = 0; Y < OutH; ++Y)
			for (int X = 0; X < OutW; ++X)
			{
				std::uint8_t* Out = &Result.Bgra[(static_cast<size_t>(Y) * OutW + X) * 4];
				int R, G, B, A;
				if (!Half)
				{
					Pixel(X, Y, R, G, B, A);
				}
				else
				{
					// average weighted by alpha so transparent pixels don't darken the edges
					int SumR = 0, SumG = 0, SumB = 0, SumA = 0;
					for (int DY = 0; DY < 2; ++DY)
						for (int DX = 0; DX < 2; ++DX)
						{
							int PR, PG, PB, PA;
							Pixel(X * 2 + DX, Y * 2 + DY, PR, PG, PB, PA);
							SumR += PR * PA; SumG += PG * PA; SumB += PB * PA; SumA += PA;
						}
					A = SumA / 4;
					R = SumA ? SumR / SumA : 0;
					G = SumA ? SumG / SumA : 0;
					B = SumA ? SumB / SumA : 0;
				}
				Out[0] = static_cast<std::uint8_t>(B);
				Out[1] = static_cast<std::uint8_t>(G);
				Out[2] = static_cast<std::uint8_t>(R);
				Out[3] = static_cast<std::uint8_t>(A);
			}

		return true;
	}

	// ------------------------------------------------------------------------------------------
	// VPK (version 2): a directory file with the tree, the data in pak01_NNN.vpk next to it

	struct Entry
	{
		std::uint16_t Archive = 0;
		std::uint32_t Offset = 0;
		std::uint32_t Length = 0;
	};

	struct State
	{
		std::mutex Lock;
		std::unordered_map<std::string, Entry> Index;
		std::atomic<bool> Ready = false;
		std::atomic<bool> Failed = false;
		std::atomic<bool> Started = false;
		std::atomic<bool> Stop = false;
		std::string BasePath;   // ".../csgo/pak01_"

		std::thread Indexer;
		std::thread Worker;
		std::mutex QueueLock;
		std::condition_variable QueueWake;
		std::deque<std::string> Queue;

		struct Decoded { std::string Path; Image Img; };
		std::mutex ReadyLock;
		std::vector<Decoded> Done;

		struct Texture
		{
			IDirect3DTexture9* Tex = nullptr;
			std::uint64_t LastUsed = 0;
			bool Missing = false;
		};
		std::unordered_map<std::string, Texture> Textures;   // render thread only
		std::unordered_set<std::string> Requested;           // render thread only
		std::uint64_t Frame = 0;
	};

	State& G()
	{
		static State S;
		return S;
	}

	const char* kFolders[] =
	{
		"resource/flash/econ/default_generated/",
		"resource/flash/econ/weapons/base_weapons/",
		"resource/flash/econ/characters/",
		"resource/flash/econ/stickers/",
		"models/player/custom_player/legacy/",
		"materials/panorama/images/icons/equipment/",   // kill feed weapon icons (SVG), for the ESP
	};
	const std::string SkyboxFolder = "materials/skybox/";

	std::string Lower(std::string S)
	{
		for (char& C : S) C = static_cast<char>(std::tolower(static_cast<unsigned char>(C)));
		return S;
	}

	bool ReadAll(HANDLE File, std::uint64_t Offset, void* Buffer, std::uint32_t Size)
	{
		std::uint8_t* Out = static_cast<std::uint8_t*>(Buffer);
		while (Size)
		{
			OVERLAPPED Overlapped{};
			Overlapped.Offset = static_cast<DWORD>(Offset & 0xFFFFFFFF);
			Overlapped.OffsetHigh = static_cast<DWORD>(Offset >> 32);
			DWORD Read = 0;
			if (!ReadFile(File, Out, Size, &Read, &Overlapped) || Read == 0) return false;
			Out += Read;
			Offset += Read;
			Size -= Read;
		}
		return true;
	}

	void IndexThread()
	{
		State& S = G();

		char Exe[MAX_PATH] = {};
		GetModuleFileNameA(nullptr, Exe, MAX_PATH);
		std::string Dir = Exe;
		Dir = Dir.substr(0, Dir.find_last_of("\\/") + 1);
		S.BasePath = Dir + "csgo\\pak01_";

		const std::string DirFile = S.BasePath + "dir.vpk";
		HANDLE File = CreateFileA(DirFile.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (File == INVALID_HANDLE_VALUE)
		{
			std::cout << "[Assets] could not open " << DirFile << "\n";
			S.Failed = true;
			return;
		}

		std::uint32_t Header[7] = {};
		bool Ok = ReadAll(File, 0, Header, 8) && Header[0] == 0x55AA1234 && Header[1] == 2 && ReadAll(File, 8, Header + 2, 20);
		std::vector<char> Tree;
		if (Ok)
		{
			Tree.resize(Header[2]);
			Ok = ReadAll(File, 28, Tree.data(), Header[2]);
		}
		CloseHandle(File);

		if (!Ok)
		{
			std::cout << "[Assets] pak01_dir.vpk has a layout I don't know\n";
			S.Failed = true;
			return;
		}

		std::unordered_map<std::string, Entry> Index;
		size_t Pos = 0;
		auto Str = [&]() -> const char*
		{
			if (Pos >= Tree.size()) return nullptr;
			const char* P = &Tree[Pos];
			Pos += std::strlen(P) + 1;
			return P;
		};

		for (;;)
		{
			const char* Ext = Str();
			if (!Ext || !*Ext) break;
			for (;;)
			{
				const char* Folder = Str();
				if (!Folder || !*Folder) break;
				const bool SkyMaterial = std::string_view(Folder) == "materials/skybox" && std::string_view(Ext) == "vmt";
				for (;;)
				{
					const char* Name = Str();
					if (!Name || !*Name) break;
					if (Pos + 18 > Tree.size()) { S.Failed = true; return; }

					std::uint32_t Crc, Offset, Length;
					std::uint16_t Preload, Archive, Term;
					std::memcpy(&Crc, &Tree[Pos], 4);
					std::memcpy(&Preload, &Tree[Pos + 4], 2);
					std::memcpy(&Archive, &Tree[Pos + 6], 2);
					std::memcpy(&Offset, &Tree[Pos + 8], 4);
					std::memcpy(&Length, &Tree[Pos + 12], 4);
					std::memcpy(&Term, &Tree[Pos + 16], 2);
					Pos += 18 + Preload;

					// The skybox picker needs only the directory entry, even for inline VMTs.
					if (!SkyMaterial && (Archive == 0x7FFF || Preload)) continue;

					std::string Path = std::strcmp(Folder, " ") == 0 ? std::string() : std::string(Folder) + "/";
					Path += Name;
					Path += ".";
					Path += Ext;

					bool Wanted = SkyMaterial;
					for (const char* Prefix : kFolders)
						if (Path.compare(0, std::strlen(Prefix), Prefix) == 0) { Wanted = true; break; }
					if (!Wanted) continue;

					Index.emplace(Lower(Path), Entry{ Archive, Offset, Length });
				}
			}
		}

		std::cout << "[Assets] read " << Index.size() << " game files from the VPK\n";

		{
			std::lock_guard Lock(S.Lock);
			S.Index = std::move(Index);
		}
		S.Ready = true;
	}

	bool ReadFromArchive(const Entry& E, std::unordered_map<unsigned, HANDLE>& Handles, std::vector<std::uint8_t>& Out)
	{
		State& S = G();

		auto It = Handles.find(E.Archive);
		if (It == Handles.end())
		{
			char Name[16];
			std::snprintf(Name, sizeof(Name), "%03u.vpk", static_cast<unsigned>(E.Archive));
			HANDLE File = CreateFileA((S.BasePath + Name).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
			It = Handles.emplace(E.Archive, File).first;
		}
		if (It->second == INVALID_HANDLE_VALUE) return false;

		Out.resize(E.Length);
		return ReadAll(It->second, E.Offset, Out.data(), E.Length);
	}

	void WorkerThread()
	{
		State& S = G();
		std::unordered_map<unsigned, HANDLE> Handles;
		std::vector<std::uint8_t> File;

		for (;;)
		{
			std::string Path;
			{
				std::unique_lock Lock(S.QueueLock);
				S.QueueWake.wait(Lock, [&] { return S.Stop || !S.Queue.empty(); });
				if (S.Stop) break;
				// newest first: what you are looking at now matters more than what you scrolled past
				Path = std::move(S.Queue.back());
				S.Queue.pop_back();
			}

			// "file.svg#24": an icon drawn at that height
			std::string FilePath = Path;
			int IconHeight = 0;
			if (const size_t Hash = Path.find('#'); Hash != std::string::npos)
			{
				FilePath = Path.substr(0, Hash);
				IconHeight = std::atoi(Path.c_str() + Hash + 1);
			}

			Entry E;
			bool Found = false;
			{
				std::lock_guard Lock(S.Lock);
				const auto It = S.Index.find(FilePath);
				if (It != S.Index.end()) { E = It->second; Found = true; }
			}

			State::Decoded Result;
			Result.Path = std::move(Path);
			if (Found && ReadFromArchive(E, Handles, File))
			{
				if (FilePath.size() > 4 && FilePath.compare(FilePath.size() - 4, 4, ".svg") == 0)
					Svg::Rasterize(std::string(File.begin(), File.end()), IconHeight > 0 ? IconHeight : 32, Result.Img.W, Result.Img.H, Result.Img.Bgra);
				else
					DecodePng(File, Result.Img);
			}

			std::lock_guard Lock(S.ReadyLock);
			S.Done.push_back(std::move(Result));
		}

		for (auto& [Archive, Handle] : Handles)
			if (Handle != INVALID_HANDLE_VALUE) CloseHandle(Handle);
	}
}

namespace GameAssets
{
	void Start()
	{
		State& S = G();
		if (S.Started.exchange(true)) return;
		S.Indexer = std::thread(IndexThread);
		S.Worker = std::thread(WorkerThread);
	}

	bool Ready() { return G().Ready; }
	bool Failed() { return G().Failed; }

	bool Has(const std::string& Path)
	{
		State& S = G();
		if (!S.Ready) return false;
		std::lock_guard Lock(S.Lock);
		return S.Index.count(Path) != 0;
	}

	std::vector<std::string> List(const std::string& Prefix, const std::string& Suffix)
	{
		State& S = G();
		std::vector<std::string> Result;
		if (!S.Ready) return Result;

		std::lock_guard Lock(S.Lock);
		for (const auto& [Path, E] : S.Index)
			if (Path.size() >= Prefix.size() + Suffix.size() && Path.compare(0, Prefix.size(), Prefix) == 0 &&
				Path.compare(Path.size() - Suffix.size(), Suffix.size(), Suffix) == 0)
				Result.push_back(Path);

		std::sort(Result.begin(), Result.end());
		return Result;
	}

	bool IsSkyboxName(std::string_view Name)
	{
		// These two stock material sets use the same flat placeholder texture.
		if (Name == "dustblank" || Name == "nukeblank") return false;
		return !Name.empty() && Name.size() < 128 &&
			Name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-") == Name.npos;
	}

	std::vector<std::string> Skyboxes()
	{
		std::unordered_map<std::string, unsigned int> Faces;
		const auto AddMaterial = [&](std::string_view File)
		{
			if (File.size() <= 6 || !File.ends_with(".vmt")) return;
			File.remove_suffix(4);
			const auto Suffix = File.substr(File.size() - 2);
			File.remove_suffix(2);
			if (!IsSkyboxName(File)) return;

			for (size_t I = 0; I < std::size(SkyboxFaces); ++I)
				if (Suffix == SkyboxFaces[I])
				{
					Faces[std::string(File)] |= 1u << I;
					break;
				}
		};

		for (const auto& Path : List(SkyboxFolder, ".vmt"))
			AddMaterial(std::string_view(Path).substr(SkyboxFolder.size()));

		namespace fs = std::filesystem;
		char Exe[MAX_PATH] = {};
		const DWORD Length = GetModuleFileNameA(nullptr, Exe, MAX_PATH);
		if (Length > 0 && Length < MAX_PATH)
		{
			const auto LooseDir = fs::path(Exe).parent_path() / "csgo" / SkyboxFolder;
			std::error_code Error;
			for (fs::directory_iterator It(LooseDir, Error), End; !Error && It != End; It.increment(Error))
			{
				std::error_code FileError;
				if (It->is_regular_file(FileError)) AddMaterial(Lower(It->path().filename().string()));
			}
		}

		constexpr unsigned int AllFaces = (1u << std::size(SkyboxFaces)) - 1u;
		std::vector<std::string> Names;
		for (const auto& [Name, Mask] : Faces)
			if (Mask == AllFaces) Names.push_back(Name);
		std::sort(Names.begin(), Names.end());
		return Names;
	}

	std::uint64_t Texture(const std::string& Path)
	{
		State& S = G();
		if (!S.Ready || Path.empty()) return 0;

		auto It = S.Textures.find(Path);
		if (It != S.Textures.end())
		{
			It->second.LastUsed = S.Frame;
			return reinterpret_cast<std::uintptr_t>(It->second.Tex);
		}

		if (S.Requested.insert(Path).second)
		{
			if (!Has(Path.substr(0, Path.find('#'))))
			{
				S.Textures[Path].Missing = true;
				return 0;
			}
			{
				std::lock_guard Lock(S.QueueLock);
				S.Queue.push_back(Path);
			}
			S.QueueWake.notify_one();
		}
		else if (S.Textures.count(Path) == 0)
		{
			// still loading: bump it to the front again, it is on screen
		}
		return 0;
	}

	std::uint64_t Icon(const std::string& Path, int Height)
	{
		return Texture(Path + "#" + std::to_string(Height));
	}

	void Pump(IDirect3DDevice9* Device)
	{
		State& S = G();
		++S.Frame;

		std::vector<State::Decoded> Ready;
		{
			std::lock_guard Lock(S.ReadyLock);
			const size_t Take = std::min<size_t>(S.Done.size(), 4);   // a few uploads a frame, no hitches
			for (size_t I = 0; I < Take; ++I) Ready.push_back(std::move(S.Done[I]));
			S.Done.erase(S.Done.begin(), S.Done.begin() + Take);
		}

		for (auto& D : Ready)
		{
			State::Texture& T = S.Textures[D.Path];
			T.LastUsed = S.Frame;
			if (D.Img.W <= 0 || !Device)
			{
				T.Missing = true;
				continue;
			}

			// the game runs on a D3D9Ex device, which has no managed pool: fall back to a dynamic default-pool texture
			IDirect3DTexture9* Tex = nullptr;
			bool Dynamic = false;
			HRESULT Result = Device->CreateTexture(D.Img.W, D.Img.H, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &Tex, nullptr);
			if (FAILED(Result) || !Tex)
			{
				Tex = nullptr;
				Dynamic = true;
				Result = Device->CreateTexture(D.Img.W, D.Img.H, 1, D3DUSAGE_DYNAMIC, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &Tex, nullptr);
			}
			if (FAILED(Result) || !Tex)
			{
				static bool Logged = false;
				if (!Logged) std::cout << "[Assets] CreateTexture failed, hr=0x" << std::hex << static_cast<unsigned long>(Result) << std::dec << "\n";
				Logged = true;
				T.Missing = true;
				continue;
			}

			D3DLOCKED_RECT Rect;
			if (SUCCEEDED(Tex->LockRect(0, &Rect, nullptr, Dynamic ? D3DLOCK_DISCARD : 0)))
			{
				for (int Y = 0; Y < D.Img.H; ++Y)
					std::memcpy(static_cast<std::uint8_t*>(Rect.pBits) + static_cast<size_t>(Y) * Rect.Pitch,
						&D.Img.Bgra[static_cast<size_t>(Y) * D.Img.W * 4], static_cast<size_t>(D.Img.W) * 4);
				Tex->UnlockRect(0);
				T.Tex = Tex;
			}
			else
			{
				Tex->Release();
				T.Missing = true;
			}
		}

		// keep a few hundred, drop what has not been drawn for a while
		constexpr size_t MaxTextures = 360;
		if (S.Textures.size() > MaxTextures)
		{
			std::vector<std::pair<std::uint64_t, std::string>> Old;
			for (const auto& [Path, T] : S.Textures)
				if (T.Tex && S.Frame - T.LastUsed > 90) Old.emplace_back(T.LastUsed, Path);
			std::sort(Old.begin(), Old.end());

			for (const auto& [Used, Path] : Old)
			{
				if (S.Textures.size() <= MaxTextures - 60) break;
				S.Textures[Path].Tex->Release();
				S.Textures.erase(Path);
				S.Requested.erase(Path);
			}
		}
	}

	void ReleaseTextures()
	{
		State& S = G();
		for (auto& [Path, T] : S.Textures)
			if (T.Tex) T.Tex->Release();
		S.Textures.clear();
		S.Requested.clear();
	}

	void Shutdown()
	{
		State& S = G();
		if (!S.Started) return;

		S.Stop = true;
		S.QueueWake.notify_all();
		if (S.Indexer.joinable()) S.Indexer.join();
		if (S.Worker.joinable()) S.Worker.join();

		for (auto& [Path, T] : S.Textures)
			if (T.Tex) T.Tex->Release();
		S.Textures.clear();
		S.Requested.clear();
		S.Started = false;
	}
}
