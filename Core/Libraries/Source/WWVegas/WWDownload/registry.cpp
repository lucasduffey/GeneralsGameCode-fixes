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

// Registry.cpp
// Simple interface for storing/retrieving registry values
// Author: Matthew D. Campbell, December 2001

#include "Registry.h"
#include <string>
#include "WWLib/settingsstore.h"

bool GetStringFromRegistry(std::string path, std::string key, std::string& val)
{
#if RTS_GENERALS
	std::string fullPath = "SOFTWARE\\Electronic Arts\\EA Games\\Generals";
#elif RTS_ZEROHOUR
	std::string fullPath = "SOFTWARE\\Electronic Arts\\EA Games\\Command and Conquer Generals Zero Hour";
#endif

	fullPath.append(path);
	char buffer[256];
	if (!SettingsStoreClass::Read_String(SettingsStoreClass::USER, fullPath.c_str(), key.c_str(), buffer, sizeof(buffer))
		&& !SettingsStoreClass::Read_String(SettingsStoreClass::MACHINE, fullPath.c_str(), key.c_str(), buffer, sizeof(buffer)))
	{
		return false;
	}

	val = buffer;
	return true;
}

bool GetUnsignedIntFromRegistry(std::string path, std::string key, unsigned int& val)
{
#if RTS_GENERALS
	std::string fullPath = "SOFTWARE\\Electronic Arts\\EA Games\\Generals";
#elif RTS_ZEROHOUR
	std::string fullPath = "SOFTWARE\\Electronic Arts\\EA Games\\Command and Conquer Generals Zero Hour";
#endif

	fullPath.append(path);
	return SettingsStoreClass::Read_Int(SettingsStoreClass::USER, fullPath.c_str(), key.c_str(), val)
		|| SettingsStoreClass::Read_Int(SettingsStoreClass::MACHINE, fullPath.c_str(), key.c_str(), val);
}

bool SetStringInRegistry( std::string path, std::string key, std::string val)
{
#if RTS_GENERALS
	std::string fullPath = "SOFTWARE\\Electronic Arts\\EA Games\\Generals";
#elif RTS_ZEROHOUR
	std::string fullPath = "SOFTWARE\\Electronic Arts\\EA Games\\Command and Conquer Generals Zero Hour";
#endif
	fullPath.append(path);

	// TheSuperHackers @fix bobtista 12/02/2026 Always write to HKCU. Per-user settings belong
	// in HKEY_CURRENT_USER and writes there should always succeed without admin privileges.
	return SettingsStoreClass::Write_String(fullPath.c_str(), key.c_str(), val.c_str());
}

bool SetUnsignedIntInRegistry( std::string path, std::string key, unsigned int val)
{
#if RTS_GENERALS
	std::string fullPath = "SOFTWARE\\Electronic Arts\\EA Games\\Generals";
#elif RTS_ZEROHOUR
	std::string fullPath = "SOFTWARE\\Electronic Arts\\EA Games\\Command and Conquer Generals Zero Hour";
#endif
	fullPath.append(path);

	// TheSuperHackers @fix bobtista 12/02/2026 Always write to HKCU. Per-user settings belong
	// in HKEY_CURRENT_USER and writes there should always succeed without admin privileges.
	return SettingsStoreClass::Write_Int(fullPath.c_str(), key.c_str(), val);
}

