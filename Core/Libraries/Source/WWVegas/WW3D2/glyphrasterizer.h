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

// Draws the characters of a system font into memory. The build links one implementation for the platform.

#pragma once

#include "WWLib/always.h"
#include "WWLib/bittype.h"

struct GlyphFontMetrics
{
	int Height;
	int Ascent;
	int Overhang;
	int MaxCharWidth;
};

class GlyphRasterizerClass
{
public:
	GlyphRasterizerClass();
	~GlyphRasterizerClass();

	// Creates the font and reads its metrics. The em height is in pixels. An average character width of 0 is the
	// default of the font. Returns false if the font cannot be created.
	bool Create_Font(const char* font_name, int em_height, int average_width, bool is_bold, GlyphFontMetrics& metrics);

	// Creates the bitmap that the characters are drawn into.
	bool Create_Bitmap(int width, int height);

	void Free();

	// Clears the bitmap and draws the character. Returns the size that the font reports for the character,
	// which can be larger than the bitmap.
	void Draw_Char(unichar ch, int x, int& char_width, int& char_height);

	// Copies the start of a row of the bitmap, as one byte of coverage for each pixel.
	void Copy_Row(int row, int width, uint8* dest) const;

private:
	GlyphRasterizerClass(const GlyphRasterizerClass&);
	GlyphRasterizerClass& operator=(const GlyphRasterizerClass&);

	struct FontData;
	FontData* Data;
};
