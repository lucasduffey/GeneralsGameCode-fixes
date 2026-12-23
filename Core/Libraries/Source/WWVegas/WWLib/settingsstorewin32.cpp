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

#include "settingsstore.h"

#include "always.h"
#include "win.h"

#include <string.h>

static bool Read_Value(SettingsStoreClass::RootType root, const char *path, const char *name, void *buffer, unsigned long size)
{
	const HKEY root_key = root == SettingsStoreClass::USER ? HKEY_CURRENT_USER : HKEY_LOCAL_MACHINE;
	HKEY key;
	if (RegOpenKeyEx(root_key, path, 0, KEY_READ, &key) != ERROR_SUCCESS) {
		return false;
	}
	unsigned long type;
	const long result = RegQueryValueEx(key, name, nullptr, &type, static_cast<unsigned char *>(buffer), &size);
	RegCloseKey(key);
	return result == ERROR_SUCCESS;
}

static bool Write_Value(const char *path, const char *name, unsigned long type, const void *value, unsigned long size)
{
	char key_class[] = "REG_NONE";
	HKEY key;
	if (RegCreateKeyEx(HKEY_CURRENT_USER, path, 0, key_class, REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &key, nullptr) != ERROR_SUCCESS) {
		return false;
	}
	const long result = RegSetValueEx(key, name, 0, type, static_cast<const unsigned char *>(value), size);
	RegCloseKey(key);
	return result == ERROR_SUCCESS;
}

bool SettingsStoreClass::Read_String(RootType root, const char *path, const char *name, char *value, size_t value_size)
{
	// The registry does not guarantee a null terminator. The additional byte adds it.
	char buffer[1024 + 1] = { 0 };
	const size_t size = value_size < sizeof(buffer) ? value_size : sizeof(buffer) - 1;
	if (!Read_Value(root, path, name, buffer, static_cast<unsigned long>(size)) || strlen(buffer) >= value_size) {
		return false;
	}
	strcpy(value, buffer);
	return true;
}

bool SettingsStoreClass::Read_Int(RootType root, const char *path, const char *name, unsigned int &value)
{
	unsigned int buffer = 0;
	if (!Read_Value(root, path, name, &buffer, sizeof(buffer))) {
		return false;
	}
	value = buffer;
	return true;
}

bool SettingsStoreClass::Write_String(const char *path, const char *name, const char *value)
{
	return Write_Value(path, name, REG_SZ, value, static_cast<unsigned long>(strlen(value) + 1));
}

bool SettingsStoreClass::Write_Int(const char *path, const char *name, unsigned int value)
{
	return Write_Value(path, name, REG_DWORD, &value, sizeof(value));
}
