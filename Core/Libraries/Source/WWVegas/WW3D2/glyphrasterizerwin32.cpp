/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "glyphrasterizer.h"
#include "ww3d.h"
#include "WWLib/win.h"

struct GlyphRasterizerClass::FontData
{
	FontData() :
		OldFont(nullptr),
		OldBitmap(nullptr),
		Font(nullptr),
		Bitmap(nullptr),
		BitmapBits(nullptr),
		MemDC(nullptr),
		BitmapWidth(0),
		BitmapHeight(0)
	{
	}

	HFONT OldFont;
	HBITMAP OldBitmap;
	HFONT Font;
	HBITMAP Bitmap;
	uint8* BitmapBits;
	HDC MemDC;
	int BitmapWidth;
	int BitmapHeight;
};

GlyphRasterizerClass::GlyphRasterizerClass() : Data(W3DNEW FontData)
{
}

GlyphRasterizerClass::~GlyphRasterizerClass()
{
	Free();
	delete Data;
}

bool GlyphRasterizerClass::Create_Font(const char* font_name, int em_height, int average_width, bool is_bold, GlyphFontMetrics& metrics)
{
	Free();

	const DWORD bold = is_bold ? FW_BOLD : FW_NORMAL;
	const DWORD italic = 0;
	Data->Font = ::CreateFont(-em_height, average_width, 0, 0, bold, italic,
		FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
		CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
		VARIABLE_PITCH, font_name);

	// Create a device context that the font and the bitmap can be selected into.
	HDC screen_dc = ::GetDC((HWND)WW3D::Get_Window());
	Data->MemDC = ::CreateCompatibleDC(screen_dc);
	::ReleaseDC((HWND)WW3D::Get_Window(), screen_dc);

	Data->OldFont = (HFONT)::SelectObject(Data->MemDC, Data->Font);

	TEXTMETRIC text_metric = { 0 };
	::GetTextMetrics(Data->MemDC, &text_metric);
	metrics.Height = text_metric.tmHeight;
	metrics.Ascent = text_metric.tmAscent;
	metrics.Overhang = text_metric.tmOverhang;
	metrics.MaxCharWidth = text_metric.tmMaxCharWidth;

	return Data->Font != nullptr;
}

bool GlyphRasterizerClass::Create_Bitmap(int width, int height)
{
	// Note: Top-down DIBs use negative height in Win32.
	BITMAPINFOHEADER bitmap_info = { 0 };
	bitmap_info.biSize = sizeof(BITMAPINFOHEADER);
	bitmap_info.biWidth = width;
	bitmap_info.biHeight = -height;
	bitmap_info.biPlanes = 1;
	bitmap_info.biBitCount = 24;
	bitmap_info.biCompression = BI_RGB;
	bitmap_info.biSizeImage = (((width * 3) + 3) & ~3) * height;

	// Create a bitmap that we can access the bits directly of.
	HDC screen_dc = ::GetDC((HWND)WW3D::Get_Window());
	Data->Bitmap = ::CreateDIBSection(screen_dc, (const BITMAPINFO*)&bitmap_info, DIB_RGB_COLORS, (void**)&Data->BitmapBits, nullptr, 0L);
	::ReleaseDC((HWND)WW3D::Get_Window(), screen_dc);

	Data->BitmapWidth = width;
	Data->BitmapHeight = height;

	Data->OldBitmap = (HBITMAP)::SelectObject(Data->MemDC, Data->Bitmap);
	::SetBkColor(Data->MemDC, RGB(0, 0, 0));
	::SetTextColor(Data->MemDC, RGB(255, 255, 255));

	return Data->Bitmap != nullptr;
}

void GlyphRasterizerClass::Free()
{
	// Select the old objects back into the device context before ours are deleted.
	if (Data->Font != nullptr) {
		::SelectObject(Data->MemDC, Data->OldFont);
		::DeleteObject(Data->Font);
		Data->Font = nullptr;
	}

	if (Data->Bitmap != nullptr) {
		::SelectObject(Data->MemDC, Data->OldBitmap);
		::DeleteObject(Data->Bitmap);
		Data->Bitmap = nullptr;
		Data->BitmapBits = nullptr;
	}

	if (Data->MemDC != nullptr) {
		::DeleteDC(Data->MemDC);
		Data->MemDC = nullptr;
	}
}

void GlyphRasterizerClass::Draw_Char(unichar ch, int x, int& char_width, int& char_height)
{
	RECT rect = { 0, 0, Data->BitmapWidth, Data->BitmapHeight };
	::ExtTextOutW(Data->MemDC, x, 0, ETO_OPAQUE, &rect, &ch, 1, nullptr);

	SIZE char_size = { 0 };
	::GetTextExtentPoint32W(Data->MemDC, &ch, 1, &char_size);
	char_width = char_size.cx;
	char_height = char_size.cy;
}

void GlyphRasterizerClass::Copy_Row(int row, int width, uint8* dest) const
{
	// The text is white on black, so any of the three color bytes is the coverage.
	const int stride = (((Data->BitmapWidth * 3) + 3) & ~3);
	const uint8* source = Data->BitmapBits + row * stride;
	for (int col = 0; col < width; ++col) {
		dest[col] = *source;
		source += 3;
	}
}
