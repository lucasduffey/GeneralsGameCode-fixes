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

// Bits that describe the layout of a vertex. The DX8 backend passes them to Direct3D unchanged,
// and DX8Backend.cpp checks that they have the same values there.

#pragma once

enum
{
	VERTEX_FORMAT_POSITION_MASK = 0x000e,
	VERTEX_FORMAT_XYZ = 0x0002,
	VERTEX_FORMAT_XYZRHW = 0x0004,
	VERTEX_FORMAT_XYZB1 = 0x0006,
	VERTEX_FORMAT_XYZB2 = 0x0008,
	VERTEX_FORMAT_XYZB3 = 0x000a,
	VERTEX_FORMAT_XYZB4 = 0x000c,
	VERTEX_FORMAT_XYZB5 = 0x000e,
	VERTEX_FORMAT_NORMAL = 0x0010,
	VERTEX_FORMAT_PSIZE = 0x0020,
	VERTEX_FORMAT_DIFFUSE = 0x0040,
	VERTEX_FORMAT_SPECULAR = 0x0080,
	VERTEX_FORMAT_TEXCOUNT_MASK = 0x0f00,
	VERTEX_FORMAT_TEXCOUNT_SHIFT = 8,
	VERTEX_FORMAT_TEX1 = 0x0100,
	VERTEX_FORMAT_TEX2 = 0x0200,
	VERTEX_FORMAT_TEX3 = 0x0300,
	VERTEX_FORMAT_TEX4 = 0x0400,
	VERTEX_FORMAT_TEX5 = 0x0500,
	VERTEX_FORMAT_TEX6 = 0x0600,
	VERTEX_FORMAT_TEX7 = 0x0700,
	VERTEX_FORMAT_TEX8 = 0x0800,
	VERTEX_FORMAT_LASTBETA_UBYTE4 = 0x1000,

	VERTEX_FORMAT_MAX_TEXCOORDS = 8
};

// Number of floats in a texture coordinate set. A set has 2 unless one of these says otherwise.
#define VERTEX_FORMAT_TEXCOORDSIZE1(index) (3 << ((index) * 2 + 16))
#define VERTEX_FORMAT_TEXCOORDSIZE2(index) (0)
#define VERTEX_FORMAT_TEXCOORDSIZE3(index) (1 << ((index) * 2 + 16))
#define VERTEX_FORMAT_TEXCOORDSIZE4(index) (2 << ((index) * 2 + 16))
