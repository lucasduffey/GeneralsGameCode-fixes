/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

#pragma once

#include "Lib/BaseType.h"

#include <cstddef>
#include <vector>

struct CursorImage
{
	Int width;
	Int height;
	ICoord2D hotSpot; ///< The pixel that points at something. Always inside the image.
	std::vector<UnsignedInt> pixels; ///< ARGB with straight alpha, from the top left to the bottom right
};

struct CursorStep
{
	size_t image; ///< Index into CursorAnimation::images
	UnsignedInt milliseconds;
};

/// The steps repeat forever. A cursor that does not move has one step.
struct CursorAnimation
{
	std::vector<CursorImage> images;
	std::vector<CursorStep> steps;
};

/// Reads the cursor files of Windows: animated ones (.ani) and single ones (.cur).
/// Returns FALSE when the data is damaged or in a format that the game does not use, such as PNG images.
Bool readCursorFile(const void* data, size_t size, CursorAnimation& animation);
