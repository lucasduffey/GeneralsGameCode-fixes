/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

// FILE: Compression.h ///////////////////////////////////////////////////////
// Author: Matthew D. Campbell
//////////////////////////////////////////////////////////////////////////////

#pragma once

// The numeric values are stored in map files (WorldBuilder writes the chosen type to the
// map's "compression" key), so existing values must never be renumbered. Value 2 and
// values 12 and above are retired and must not be reused.
enum CompressionType
{
	COMPRESSION_NONE = 0,
	COMPRESSION_REFPACK = 1,
	COMPRESSION_ZLIB1 = 3,
	COMPRESSION_ZLIB2 = 4,
	COMPRESSION_ZLIB3 = 5,
	COMPRESSION_ZLIB4 = 6,
	COMPRESSION_ZLIB5 = 7,
	COMPRESSION_ZLIB6 = 8,
	COMPRESSION_ZLIB7 = 9,
	COMPRESSION_ZLIB8 = 10,
	COMPRESSION_ZLIB9 = 11,

	COMPRESSION_COUNT,
	COMPRESSION_MIN = COMPRESSION_NONE,
	COMPRESSION_MAX = COMPRESSION_COUNT - 1,
};

class CompressionManager
{
public:

	// True only for values that name a supported compression type. Values between
	// COMPRESSION_MIN and COMPRESSION_MAX are not all valid, so check before use.
	static Bool isValidCompressionType( Int compType );

	static Bool isDataCompressed( const void *mem, Int len );
	static CompressionType getCompressionType( const void *mem, Int len );

	static Int getMaxCompressedSize( Int uncompressedLen, CompressionType compType );
	static Int getUncompressedSize( const void *mem, Int len );

	static Int compressData( CompressionType compType, void *src, Int srcLen, void *dest, Int destLen ); // 0 on error
	static Int decompressData( void *src, Int srcLen, void *dest, Int destLen ); // 0 on error

	static const char *getCompressionNameByType( CompressionType compType );

	// For perf timers, so we can have separate ones for compression/decompression
	static const char *getDecompressionNameByType( CompressionType compType );

	static CompressionType getPreferredCompression();
};
