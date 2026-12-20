#include "Svg.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace
{
	struct Pt { float X, Y; };
	struct Matrix { float A = 1, B = 0, C = 0, D = 1, E = 0, F = 0; };

	Pt Apply(const Matrix& M, Pt P) { return { M.A * P.X + M.C * P.Y + M.E, M.B * P.X + M.D * P.Y + M.F }; }

	using Contour = std::vector<Pt>;

	// ---- numbers: "-0.5-0.3", ".5.3", "1e-3" all split the way SVG wants
	struct Numbers
	{
		const char* P;
		const char* End;

		void SkipSep() { while (P < End && (std::isspace(static_cast<unsigned char>(*P)) || *P == ',')) ++P; }

		bool Next(float& Out)
		{
			SkipSep();
			if (P >= End) return false;
			const char* S = P;
			if (*P == '+' || *P == '-') ++P;
			bool Digits = false, Dot = false;
			while (P < End)
			{
				if (std::isdigit(static_cast<unsigned char>(*P))) { Digits = true; ++P; }
				else if (*P == '.' && !Dot) { Dot = true; ++P; }
				else break;
			}
			if (P < End && (*P == 'e' || *P == 'E') && Digits)
			{
				const char* Save = P++;
				if (P < End && (*P == '+' || *P == '-')) ++P;
				if (P < End && std::isdigit(static_cast<unsigned char>(*P))) { while (P < End && std::isdigit(static_cast<unsigned char>(*P))) ++P; }
				else P = Save;
			}
			if (!Digits) { P = S; return false; }
			Out = std::strtof(std::string(S, P).c_str(), nullptr);
			return true;
		}

		bool PeekNumber()
		{
			SkipSep();
			return P < End && (std::isdigit(static_cast<unsigned char>(*P)) || *P == '-' || *P == '+' || *P == '.');
		}
	};

	void Cubic(Contour& C, Pt P0, Pt P1, Pt P2, Pt P3, int Steps)
	{
		for (int I = 1; I <= Steps; ++I)
		{
			const float T = static_cast<float>(I) / Steps, U = 1.f - T;
			const float A = U * U * U, B = 3 * U * U * T, Cc = 3 * U * T * T, D = T * T * T;
			C.push_back({ A * P0.X + B * P1.X + Cc * P2.X + D * P3.X, A * P0.Y + B * P1.Y + Cc * P2.Y + D * P3.Y });
		}
	}

	void Quad(Contour& C, Pt P0, Pt P1, Pt P2, int Steps)
	{
		for (int I = 1; I <= Steps; ++I)
		{
			const float T = static_cast<float>(I) / Steps, U = 1.f - T;
			C.push_back({ U * U * P0.X + 2 * U * T * P1.X + T * T * P2.X, U * U * P0.Y + 2 * U * T * P1.Y + T * T * P2.Y });
		}
	}

	void ParsePath(const std::string& D, std::vector<Contour>& Out, int Steps)
	{
		Numbers N{ D.data(), D.data() + D.size() };
		Pt Cur{}, Start{}, LastCtrl{};
		char Cmd = 0, Prev = 0;
		Contour C;

		auto Flush = [&] { if (C.size() > 2) Out.push_back(C); C.clear(); };

		while (true)
		{
			N.SkipSep();
			if (N.P >= N.End) break;
			if (std::isalpha(static_cast<unsigned char>(*N.P))) Cmd = *N.P++;
			else if (!Cmd) { ++N.P; continue; }

			const bool Rel = std::islower(static_cast<unsigned char>(Cmd)) != 0;
			const char Up = static_cast<char>(std::toupper(static_cast<unsigned char>(Cmd)));
			auto Rd = [&](Pt& P) { float X, Y; if (!N.Next(X) || !N.Next(Y)) return false; P = Rel ? Pt{ Cur.X + X, Cur.Y + Y } : Pt{ X, Y }; return true; };

			bool Ok = true;
			switch (Up)
			{
			case 'M':
			{
				Pt P; if (!(Ok = Rd(P))) break;
				Flush(); Cur = Start = P; C.push_back(P);
				Cmd = Rel ? 'l' : 'L';   // more pairs after a moveto are linetos
				break;
			}
			case 'L': { Pt P; if (!(Ok = Rd(P))) break; if (C.empty()) C.push_back(Cur); Cur = P; C.push_back(P); break; }
			case 'H': { float X; if (!(Ok = N.Next(X))) break; if (C.empty()) C.push_back(Cur); Cur.X = Rel ? Cur.X + X : X; C.push_back(Cur); break; }
			case 'V': { float Y; if (!(Ok = N.Next(Y))) break; if (C.empty()) C.push_back(Cur); Cur.Y = Rel ? Cur.Y + Y : Y; C.push_back(Cur); break; }
			case 'C':
			{
				Pt A, B, P; if (!(Ok = Rd(A) && Rd(B) && Rd(P))) break;
				if (C.empty()) C.push_back(Cur);
				Cubic(C, Cur, A, B, P, Steps); LastCtrl = B; Cur = P; break;
			}
			case 'S':
			{
				Pt B, P; if (!(Ok = Rd(B) && Rd(P))) break;
				const char Pu = static_cast<char>(std::toupper(static_cast<unsigned char>(Prev)));
				const Pt A = (Pu == 'C' || Pu == 'S') ? Pt{ 2 * Cur.X - LastCtrl.X, 2 * Cur.Y - LastCtrl.Y } : Cur;
				if (C.empty()) C.push_back(Cur);
				Cubic(C, Cur, A, B, P, Steps); LastCtrl = B; Cur = P; break;
			}
			case 'Q':
			{
				Pt A, P; if (!(Ok = Rd(A) && Rd(P))) break;
				if (C.empty()) C.push_back(Cur);
				Quad(C, Cur, A, P, Steps); LastCtrl = A; Cur = P; break;
			}
			case 'T':
			{
				Pt P; if (!(Ok = Rd(P))) break;
				const char Pu = static_cast<char>(std::toupper(static_cast<unsigned char>(Prev)));
				const Pt A = (Pu == 'Q' || Pu == 'T') ? Pt{ 2 * Cur.X - LastCtrl.X, 2 * Cur.Y - LastCtrl.Y } : Cur;
				if (C.empty()) C.push_back(Cur);
				Quad(C, Cur, A, P, Steps); LastCtrl = A; Cur = P; break;
			}
			case 'Z':
				Flush(); Cur = Start; Cmd = 0;
				break;
			default:   // arcs etc.: none of the icons use them; skip the numbers
			{
				float Skip; while (N.Next(Skip)) {}
				Cmd = 0;
				break;
			}
			}
			Prev = Up;
			if (!Ok) { Cmd = 0; if (N.P < N.End && !std::isalpha(static_cast<unsigned char>(*N.P))) ++N.P; }
		}
		Flush();
	}

	std::string Attr(const std::string& Tag, const char* Name)
	{
		const std::string Key = std::string(Name) + "=\"";
		size_t Pos = 0;
		while ((Pos = Tag.find(Key, Pos)) != std::string::npos)
		{
			// a whole attribute name, not the end of a longer one (fill vs. enable-background etc.)
			if (Pos == 0 || std::isspace(static_cast<unsigned char>(Tag[Pos - 1])))
			{
				const size_t B = Pos + Key.size();
				const size_t E = Tag.find('"', B);
				return E == std::string::npos ? std::string() : Tag.substr(B, E - B);
			}
			Pos += Key.size();
		}
		return {};
	}

	float NumAttr(const std::string& Tag, const char* Name, float Def = 0.f)
	{
		const std::string V = Attr(Tag, Name);
		return V.empty() ? Def : std::strtof(V.c_str(), nullptr);
	}

	Matrix ParseTransform(const std::string& T)
	{
		Matrix M;
		if (T.empty()) return M;
		const size_t Open = T.find('(');
		if (Open == std::string::npos) return M;
		const std::string Kind = T.substr(0, Open);
		Numbers N{ T.data() + Open + 1, T.data() + T.size() };
		float V[6]{}; int Count = 0;
		while (Count < 6 && N.Next(V[Count])) ++Count;

		if (Kind.find("matrix") != std::string::npos && Count == 6) { M.A = V[0]; M.B = V[1]; M.C = V[2]; M.D = V[3]; M.E = V[4]; M.F = V[5]; }
		else if (Kind.find("translate") != std::string::npos && Count >= 1) { M.E = V[0]; M.F = Count > 1 ? V[1] : 0.f; }
		else if (Kind.find("scale") != std::string::npos && Count >= 1) { M.A = V[0]; M.D = Count > 1 ? V[1] : V[0]; }
		return M;
	}

	// Coverage of the contours on a W x H grid: 5 sub-rows a pixel, exact coverage along each sub-row.
	void Fill(const std::vector<Contour>& Contours, bool EvenOdd, int W, int H, std::vector<float>& Cov)
	{
		struct Edge { float X0, Y0, X1, Y1; int Dir; };
		std::vector<Edge> Edges;
		for (const Contour& C : Contours)
			for (size_t I = 0; I < C.size(); ++I)
			{
				Pt A = C[I], B = C[(I + 1) % C.size()];
				if (A.Y == B.Y) continue;
				int Dir = 1;
				if (A.Y > B.Y) { std::swap(A, B); Dir = -1; }
				Edges.push_back({ A.X, A.Y, B.X, B.Y, Dir });
			}
		if (Edges.empty()) return;

		constexpr int Sub = 5;
		std::vector<std::pair<float, int>> Hits;
		std::vector<float> Row(W + 2);

		for (int Y = 0; Y < H; ++Y)
		{
			std::fill(Row.begin(), Row.end(), 0.f);
			for (int S = 0; S < Sub; ++S)
			{
				const float Sy = Y + (S + 0.5f) / Sub;
				Hits.clear();
				for (const Edge& E : Edges)
					if (Sy >= E.Y0 && Sy < E.Y1)
						Hits.push_back({ E.X0 + (Sy - E.Y0) * (E.X1 - E.X0) / (E.Y1 - E.Y0), E.Dir });
				if (Hits.size() < 2) continue;
				std::sort(Hits.begin(), Hits.end(), [](const auto& A, const auto& B) { return A.first < B.first; });

				int Wind = 0;
				for (size_t I = 0; I + 1 < Hits.size(); ++I)
				{
					Wind += EvenOdd ? 1 : Hits[I].second;
					const bool Inside = EvenOdd ? (Wind & 1) != 0 : Wind != 0;
					if (!Inside) continue;

					// span [A, B) adds its overlap with each pixel
					const float A = std::clamp(Hits[I].first, 0.f, static_cast<float>(W));
					const float B = std::clamp(Hits[I + 1].first, 0.f, static_cast<float>(W));
					if (B <= A) continue;
					const int Ia = static_cast<int>(A), Ib = static_cast<int>(B);
					if (Ia == Ib) { Row[Ia] += B - A; continue; }
					Row[Ia] += (Ia + 1) - A;
					for (int X = Ia + 1; X < Ib; ++X) Row[X] += 1.f;
					if (Ib < W) Row[Ib] += B - Ib;
				}
			}
			for (int X = 0; X < W; ++X) Cov[static_cast<size_t>(Y) * W + X] = std::min(1.f, Row[X] / Sub);
		}
	}
}

namespace Svg
{
	bool Rasterize(const std::string& Text, int Height, int& OutW, int& OutH, std::vector<std::uint8_t>& OutBgra)
	{
		const size_t SvgAt = Text.find("<svg");
		if (SvgAt == std::string::npos || Height <= 0) return false;
		const std::string SvgTag = Text.substr(SvgAt, Text.find('>', SvgAt) - SvgAt);

		float Vx = 0, Vy = 0, Vw = 0, Vh = 0;
		{
			const std::string VB = Attr(SvgTag, "viewBox");
			Numbers N{ VB.data(), VB.data() + VB.size() };
			if (!(N.Next(Vx) && N.Next(Vy) && N.Next(Vw) && N.Next(Vh)))
			{
				Vx = Vy = 0;
				Vw = NumAttr(SvgTag, "width");
				Vh = NumAttr(SvgTag, "height");
			}
		}
		if (Vw <= 0 || Vh <= 0) return false;

		const float Scale = Height / Vh;
		const int W = std::max(1, static_cast<int>(std::ceil(Vw * Scale)));
		const int H = Height;
		const int Steps = 10;

		std::vector<float> Alpha(static_cast<size_t>(W) * H, 0.f), Cov(Alpha.size());

		size_t Pos = SvgAt + 1;
		int SkipDepth = 0;   // inside <symbol> / <defs>
		while ((Pos = Text.find('<', Pos)) != std::string::npos)
		{
			const size_t End = Text.find('>', Pos);
			if (End == std::string::npos) break;
			const std::string Tag = Text.substr(Pos + 1, End - Pos - 1);
			Pos = End + 1;
			if (Tag.empty() || Tag[0] == '!' || Tag[0] == '?') continue;

			const bool Closing = Tag[0] == '/';
			const bool SelfClosing = Tag.back() == '/';
			size_t NameEnd = Closing ? 1 : 0;
			while (NameEnd < Tag.size() && !std::isspace(static_cast<unsigned char>(Tag[NameEnd])) && Tag[NameEnd] != '/') ++NameEnd;
			const std::string Name = Tag.substr(Closing ? 1 : 0, NameEnd - (Closing ? 1 : 0));

			if (Name == "symbol" || Name == "defs" || Name == "clipPath" || Name == "mask")
			{
				if (Closing) SkipDepth = std::max(0, SkipDepth - 1);
				else if (!SelfClosing) ++SkipDepth;
				continue;
			}
			if (Closing || SkipDepth) continue;

			std::vector<Contour> Shape;
			if (Name == "path")
				ParsePath(Attr(Tag, "d"), Shape, Steps);
			else if (Name == "polygon" || Name == "polyline")
			{
				const std::string P = Attr(Tag, "points");
				Numbers N{ P.data(), P.data() + P.size() };
				Contour C; float X, Y;
				while (N.Next(X) && N.Next(Y)) C.push_back({ X, Y });
				if (C.size() > 2) Shape.push_back(std::move(C));
			}
			else if (Name == "rect")
			{
				const float X = NumAttr(Tag, "x"), Y = NumAttr(Tag, "y"), Rw = NumAttr(Tag, "width"), Rh = NumAttr(Tag, "height");
				if (Rw > 0 && Rh > 0) Shape.push_back({ { X, Y }, { X + Rw, Y }, { X + Rw, Y + Rh }, { X, Y + Rh } });
			}
			else
				continue;

			const std::string FillV = Attr(Tag, "fill");
			if (FillV == "none" || Shape.empty()) continue;
			const float Opacity = std::clamp(NumAttr(Tag, "fill-opacity", 1.f) * NumAttr(Tag, "opacity", 1.f), 0.f, 1.f);
			const bool EvenOdd = Attr(Tag, "fill-rule") == "evenodd";

			// element transform, then viewBox -> pixels
			const Matrix M = ParseTransform(Attr(Tag, "transform"));
			for (Contour& C : Shape)
				for (Pt& P : C)
				{
					P = Apply(M, P);
					P = { (P.X - Vx) * Scale, (P.Y - Vy) * Scale };
				}

			std::fill(Cov.begin(), Cov.end(), 0.f);
			Fill(Shape, EvenOdd, W, H, Cov);
			for (size_t I = 0; I < Alpha.size(); ++I)
			{
				const float A = Cov[I] * Opacity;
				Alpha[I] = A + Alpha[I] * (1.f - A);
			}
		}

		OutW = W;
		OutH = H;
		OutBgra.assign(static_cast<size_t>(W) * H * 4, 255);
		for (size_t I = 0; I < Alpha.size(); ++I)
			OutBgra[I * 4 + 3] = static_cast<std::uint8_t>(std::lround(std::clamp(Alpha[I], 0.f, 1.f) * 255.f));
		return true;
	}
}
