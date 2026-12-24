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
#include "WWDebug/wwdebug.h"

#include <string.h>

// Stand-in until the window and the menus work here. The characters take up space, so text can be laid out,
// but nothing is drawn.

struct GlyphRasterizerClass::FontData
{
	int CharWidth = 0;
	int CharHeight = 0;
};

GlyphRasterizerClass::GlyphRasterizerClass() : Data(new FontData)
{
}

GlyphRasterizerClass::~GlyphRasterizerClass()
{
	delete Data;
}

bool GlyphRasterizerClass::Create_Font(const char* font_name, int em_height, int average_width, bool, GlyphFontMetrics& metrics)
{
	WWDEBUG_SAY(("Fonts are not available on this platform yet. Text in '%s' is not drawn", font_name));

	Data->CharWidth = average_width > 0 ? average_width : em_height / 2;
	Data->CharHeight = em_height + em_height / 6;

	metrics.Height = Data->CharHeight;
	metrics.Ascent = em_height;
	metrics.Overhang = 0;
	metrics.MaxCharWidth = Data->CharWidth;
	return true;
}

bool GlyphRasterizerClass::Create_Bitmap(int, int)
{
	return true;
}

void GlyphRasterizerClass::Free()
{
	*Data = FontData();
}

void GlyphRasterizerClass::Draw_Char(unichar, int, int& char_width, int& char_height)
{
	char_width = Data->CharWidth;
	char_height = Data->CharHeight;
}

void GlyphRasterizerClass::Copy_Row(int, int width, uint8* dest) const
{
	memset(dest, 0, width);
}
