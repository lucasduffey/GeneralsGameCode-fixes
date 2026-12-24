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

// This file contains string macros and alias functions to help compiling on non-windows platforms
#pragma once
#include <ctype.h>
#include <string.h>
#include <strings.h>

typedef const char* LPCSTR;
typedef char* LPSTR;

// String functions
// GameSpy declares this function with C linkage too.
extern "C" inline char *_strlwr(char *str) {
  for (int i = 0; str[i] != '\0'; i++) {
    str[i] = tolower(str[i]);
  }
  return str;
}

#define strlwr _strlwr
// Writes a number in a base from 2 to 36. Like on Windows, only base 10 writes a sign.
inline char* itoa(int value, char* str, int base)
{
  unsigned int rest = value;
  char* out = str;
  if (base == 10 && value < 0)
  {
    *out++ = '-';
    rest = 0u - rest;
  }
  char digits[32];
  int count = 0;
  do
  {
    digits[count++] = "0123456789abcdefghijklmnopqrstuvwxyz"[rest % base];
    rest /= base;
  } while (rest != 0);
  while (count > 0)
    *out++ = digits[--count];
  *out = '\0';
  return str;
}
#define _itoa itoa

#define stricmp strcasecmp
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _strcmpi strcasecmp
#define _strdup strdup
#define strnicmp strncasecmp
#define strcmpi strcasecmp

#define strupr _strupr
extern "C" inline char* _strupr(char* str)
{
  for (int i = 0; str[i] != '\0'; i++) {
    str[i] = toupper(str[i]);
  }
  return str;
}

inline int lstrlen(const char* str) { return str != nullptr ? (int)strlen(str) : 0; }
inline int lstrcmpi(const char* left, const char* right) { return strcasecmp(left, right); }
inline char* lstrcpy(char* dest, const char* src) { return strcpy(dest, src); }
inline char* lstrcat(char* dest, const char* src) { return strcat(dest, src); }
inline char* lstrcpyn(char* dest, const char* src, int size)
{
  if (size > 0) {
    size_t length = strnlen(src, size - 1);
    memcpy(dest, src, length);
    dest[length] = '\0';
  }
  return dest;
}
