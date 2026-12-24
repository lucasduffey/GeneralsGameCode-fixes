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
#include "fontfinder.h"
#include "WWDebug/wwdebug.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_SYNTHESIS_H
#include FT_TRUETYPE_TABLES_H

#include <algorithm>
#include <vector>

// Draws with FreeType, and takes the sizes from the same values of the font as Windows does, so that text takes up
// about the same space.

struct GlyphRasterizerClass::FontData
{
	FT_Library Library = nullptr;
	FT_Face Face = nullptr;
	int Height = 0;
	int Ascent = 0;
	bool IsEmboldened = false;

	std::vector<uint8> Bitmap;
	int BitmapWidth = 0;
	int BitmapHeight = 0;
};

GlyphRasterizerClass::GlyphRasterizerClass() : Data(new FontData)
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

	FontFile file;
	if (!Find_Font_File(font_name, is_bold, file)) {
		WWDEBUG_SAY(("Found no font for '%s'", font_name));
		return false;
	}
	if (FT_Init_FreeType(&Data->Library) != 0
		|| FT_New_Face(Data->Library, file.path.c_str(), file.face_index, &Data->Face) != 0
		|| FT_Set_Pixel_Sizes(Data->Face, 0, em_height) != 0) {
		WWDEBUG_SAY(("Failed to read the font '%s' from '%s'", font_name, file.path.c_str()));
		Free();
		return false;
	}
	WWDEBUG_SAY(("Font '%s' uses '%s'", font_name, file.path.c_str()));

	const FT_Face face = Data->Face;
	const TT_OS2* os2 = static_cast<const TT_OS2*>(FT_Get_Sfnt_Table(face, FT_SFNT_OS2));
	if (average_width > 0 && os2 != nullptr && os2->xAvgCharWidth > 0) {
		// Squeezes or stretches the font until its average character has this width.
		const FT_Long em_width = FT_MulDiv(average_width, face->units_per_EM, os2->xAvgCharWidth);
		FT_Set_Pixel_Sizes(face, std::max<FT_Long>(1, em_width), em_height);
	}

	const FT_Size_Metrics& size = face->size->metrics;
	if (os2 != nullptr && os2->usWinAscent + os2->usWinDescent > 0) {
		Data->Ascent = (FT_MulFix(os2->usWinAscent, size.y_scale) + 32) >> 6;
		Data->Height = Data->Ascent + ((FT_MulFix(os2->usWinDescent, size.y_scale) + 32) >> 6);
	}
	else {
		Data->Ascent = size.ascender >> 6;
		Data->Height = Data->Ascent - (size.descender >> 6);
	}
	Data->IsEmboldened = is_bold && (face->style_flags & FT_STYLE_FLAG_BOLD) == 0;

	metrics.Height = Data->Height;
	metrics.Ascent = Data->Ascent;
	metrics.Overhang = 0;
	metrics.MaxCharWidth = (size.max_advance + 63) >> 6;
	return true;
}

bool GlyphRasterizerClass::Create_Bitmap(int width, int height)
{
	Data->Bitmap.assign(std::size_t(width) * height, 0);
	Data->BitmapWidth = width;
	Data->BitmapHeight = height;
	return true;
}

void GlyphRasterizerClass::Free()
{
	FT_Done_Face(Data->Face);
	FT_Done_FreeType(Data->Library);
	*Data = FontData();
}

void GlyphRasterizerClass::Draw_Char(unichar ch, int x, int& char_width, int& char_height)
{
	std::fill(Data->Bitmap.begin(), Data->Bitmap.end(), uint8(0));
	char_width = 0;
	char_height = 0;
	if (Data->Face == nullptr) {
		return;
	}

	// The font draws a box for a character that it does not have.
	const FT_GlyphSlot glyph = Data->Face->glyph;
	if (FT_Load_Char(Data->Face, ch, FT_LOAD_DEFAULT) != 0) {
		return;
	}
	if (Data->IsEmboldened) {
		FT_GlyphSlot_Embolden(glyph);
	}
	if (FT_Render_Glyph(glyph, FT_RENDER_MODE_NORMAL) != 0) {
		return;
	}
	char_width = (glyph->advance.x + 32) >> 6;
	char_height = Data->Height;

	const FT_Bitmap& source = glyph->bitmap;
	if (source.pixel_mode != FT_PIXEL_MODE_GRAY) {
		return;
	}
	const int left = x + glyph->bitmap_left;
	const int top = Data->Ascent - glyph->bitmap_top;
	const int first_col = std::max(0, -left);
	const int last_col = std::min(int(source.width), Data->BitmapWidth - left);
	const int first_row = std::max(0, -top);
	const int last_row = std::min(int(source.rows), Data->BitmapHeight - top);
	for (int row = first_row; row < last_row && first_col < last_col; ++row) {
		const uint8* pixels = source.buffer + row * source.pitch;
		std::copy(pixels + first_col, pixels + last_col, Data->Bitmap.begin() + (top + row) * Data->BitmapWidth + left + first_col);
	}
}

void GlyphRasterizerClass::Copy_Row(int row, int width, uint8* dest) const
{
	std::copy_n(Data->Bitmap.begin() + row * Data->BitmapWidth, width, dest);
}
