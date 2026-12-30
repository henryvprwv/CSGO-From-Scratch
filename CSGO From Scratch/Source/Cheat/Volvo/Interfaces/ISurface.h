#pragma once

#include <Utility/Memory/Memory.h>
#include <Volvo/Classes/Color.h>
#include <Volvo/Classes/Vector.h>
#include <string>

// https://github.com/ValveSoftware/source-sdk-2013/blob/e1f1fd42271805072f052051c26c21caa2c87b04/src/public/vgui/ISurface.h#L120-L403

class ISurface
{
public:
	bool SetupFont()
	{
		Font = GetMemory()->Call<std::uint32_t>(this, 71); //CreateFont
		if (!GetMemory()->Call<bool>(this, 72, Font, "Tahoma", 16, 500, 0, 0, 0, 0, 0)) return false; //SetFontGlyphSet
		GetMemory()->Call<void>(this, 23, Font); //DrawSetTextFont
		this->DrawSetColor(Color::White);
		return true;
	}

	void DrawSetColor(int r, int g, int b, int a)
	{
		return GetMemory()->Call<void>(this, 15, r, g, b, a);
	}

	void DrawSetColor(Color Clr)
	{
		DrawSetColor(Clr.R, Clr.G, Clr.B, Clr.A);
	}

	void DrawFilledRect(int x0, int y0, int x1, int y1)
	{
		return GetMemory()->Call<void>(this, 16, x0, y0, x1, y1);
	}

	void DrawFilledRect(Vector A, Vector B)
	{
		DrawFilledRect((int)(A.X), (int)(A.Y), (int)(B.X), (int)(B.Y));
	}

	void DrawOutlinedRect(int x0, int y0, int x1, int y1)
	{
		return GetMemory()->Call<void>(this, 18, x0, y0, x1, y1);
	}

	void DrawOutlinedRect(Vector A, Vector B)
	{
		DrawOutlinedRect((int)(A.X), (int)(A.Y), (int)(B.X), (int)(B.Y));
	}

	void DrawLine(int x0, int y0, int x1, int y1)
	{
		return GetMemory()->Call<void>(this, 19, x0, y0, x1, y1);
	}

	void DrawLine(Vector A, Vector B)
	{
		DrawLine((int)(A.X), (int)(A.Y), (int)(B.X), (int)(B.Y));
	}

	void DrawSetTextColor(int r, int g, int b, int a)
	{
		return GetMemory()->Call<void>(this, 25, r, g, b, a);
	}

	void DrawSetTextColor(Color Clr)
	{
		DrawSetTextColor(Clr.R, Clr.G, Clr.B, Clr.A);
	}

	void DrawPrintText(Vector Pos, std::wstring Text, Color Clr = Color::White)
	{
		DrawSetTextColor(Clr);
		GetMemory()->Call<void>(this, 23, Font);
		GetMemory()->Call<void>(this, 26, (int)Pos.X, (int)Pos.Y); //DrawSetTextPos
		GetMemory()->Call<void>(this, 28, Text.c_str(), (int)Text.length(), 0);
	}

private:
	inline static std::uint32_t Font = 0;
};
