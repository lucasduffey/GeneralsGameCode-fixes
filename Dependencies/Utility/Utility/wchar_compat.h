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
#include <stdarg.h>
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

inline const unichar* wcschr(const unichar* str, unichar c)
{
  for (; *str != c; ++str)
  {
    if (!*str)
      return nullptr;
  }
  return str;
}

inline unichar* wcschr(unichar* str, unichar c)
{
  return const_cast<unichar*>(wcschr(const_cast<const unichar*>(str), c));
}

inline const unichar* wcsrchr(const unichar* str, unichar c)
{
  const unichar* found = nullptr;
  for (;; ++str)
  {
    if (*str == c)
      found = str;
    if (!*str)
      return found;
  }
}

inline unichar* wcsrchr(unichar* str, unichar c)
{
  return const_cast<unichar*>(wcsrchr(const_cast<const unichar*>(str), c));
}

inline size_t wcscspn(const unichar* str, const unichar* reject)
{
  const unichar* end = str;
  while (*end && !wcschr(reject, *end))
    ++end;
  return end - str;
}

inline size_t wcsspn(const unichar* str, const unichar* accept)
{
  const unichar* end = str;
  while (*end && wcschr(accept, *end))
    ++end;
  return end - str;
}

inline const unichar* wcspbrk(const unichar* str, const unichar* accept)
{
  str += wcscspn(str, accept);
  return *str ? str : nullptr;
}

inline unichar* wcspbrk(unichar* str, const unichar* accept)
{
  return const_cast<unichar*>(wcspbrk(const_cast<const unichar*>(str), accept));
}

inline int wcsncmp(const unichar* str1, const unichar* str2, size_t count)
{
  for (; count > 0; --count, ++str1, ++str2)
  {
    if (*str1 != *str2 || !*str1)
      return (int)*str1 - (int)*str2;
  }
  return 0;
}

inline const unichar* wcsstr(const unichar* str, const unichar* find)
{
  const size_t length = wcslen(find);
  for (;; ++str)
  {
    if (wcsncmp(str, find, length) == 0)
      return str;
    if (!*str)
      return nullptr;
  }
}

inline unichar* wcsstr(unichar* str, const unichar* find)
{
  return const_cast<unichar*>(wcsstr(const_cast<const unichar*>(str), find));
}

inline unichar* wcscat(unichar* dst, const unichar* src)
{
  wcscpy(dst + wcslen(dst), src);
  return dst;
}

inline unichar* wcsncpy(unichar* dst, const unichar* src, size_t count)
{
  size_t i = 0;
  for (; i < count && src[i]; ++i)
    dst[i] = src[i];
  for (; i < count; ++i)
    dst[i] = 0;
  return dst;
}

inline int _wtoi(const unichar* str)
{
  while (*str == ' ' || (*str >= '\t' && *str <= '\r'))
    ++str;
  const bool negative = *str == '-';
  if (*str == '-' || *str == '+')
    ++str;
  long long value = 0;
  for (; *str >= '0' && *str <= '9'; ++str)
  {
    value = value * 10 + (*str - '0');
    if (value > 2147483648LL)
      value = 2147483648LL;
  }
  value = negative ? -value : value;
  return value > 2147483647LL ? 2147483647 : (int)value;
}

inline int iswascii(wint_t c)
{
  return c < 0x80;
}

// Formats with the Windows meaning of the conversions: in a wide format %s and %c take wide text,
// %S, %C, %hs and %hc take narrow text. Returns -1 when the result does not fit, like Windows.
// Implemented in WWLib/wideformat.cpp.
int vswprintf(unichar* buffer, size_t count, const unichar* format, va_list args);
int swprintf(unichar* buffer, size_t count, const unichar* format, ...);

// The format must be ASCII text without names of days or months. Returns 0 when the result does not fit.
size_t wcsftime(unichar* buffer, size_t count, const unichar* format, const struct tm* time);

// MultiByteToWideChar
#define CP_ACP 0
#define MultiByteToWideChar(cp, flags, mbstr, cb, wcstr, cch) mbstowcs(wcstr, mbstr, cch)
#define WideCharToMultiByte(cp, flags, wcstr, cch, mbstr, cb, defchar, used) wcstombs(mbstr, wcstr, cb)

