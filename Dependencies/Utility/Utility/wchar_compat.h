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

// This file contains WCHAR and related macros for compatibility with non-windows platforms.
#pragma once
#include <stddef.h>
#include <wchar.h>
#include <wctype.h>

// WCHAR
typedef wchar_t WCHAR;
typedef const WCHAR* LPCWSTR;
typedef WCHAR* LPWSTR;

#define _wcsicmp wcscasecmp
#define wcsicmp wcscasecmp

// Wide string functions for unichar, which is not wchar_t on these platforms.
inline size_t wcslen(const unichar* str)
{
  const unichar* end = str;
  while (*end)
    ++end;
  return end - str;
}

inline int wcscmp(const unichar* str1, const unichar* str2)
{
  while (*str1 && *str1 == *str2)
  {
    ++str1;
    ++str2;
  }
  return (int)*str1 - (int)*str2;
}

inline int wcscasecmp(const unichar* str1, const unichar* str2)
{
  while (*str1 && towlower(*str1) == towlower(*str2))
  {
    ++str1;
    ++str2;
  }
  return (int)towlower(*str1) - (int)towlower(*str2);
}

inline unichar* wcscpy(unichar* dst, const unichar* src)
{
  unichar* begin = dst;
  while ((*dst++ = *src++) != 0) {}
  return begin;
}

// MultiByteToWideChar
#define CP_ACP 0
#define MultiByteToWideChar(cp, flags, mbstr, cb, wcstr, cch) mbstowcs(wcstr, mbstr, cch)
#define WideCharToMultiByte(cp, flags, wcstr, cch, mbstr, cb, defchar, used) wcstombs(mbstr, wcstr, cb)

