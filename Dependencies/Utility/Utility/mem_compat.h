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

// This file contains the _alloca macro for alloca and the Windows heap functions, which are used in the codebase.
#pragma once

#include <alloca.h>
#define _alloca alloca

// The heap functions of Windows that the memory manager and the system allocator use.
#include <stddef.h>
#include <stdlib.h>
#ifdef __APPLE__
#include <malloc/malloc.h>
#else
#include <malloc.h>
#endif

#define GMEM_FIXED 0

inline void* GlobalAlloc(unsigned int, size_t size)
{
  return malloc(size);
}

inline void* GlobalFree(void* memory)
{
  free(memory);
  return nullptr;
}

inline size_t GlobalSize(void* memory)
{
#ifdef __APPLE__
  return malloc_size(memory);
#else
  return malloc_usable_size(memory);
#endif
}
