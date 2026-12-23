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

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/SystemFiles.h"
#include "Common/SystemProcess.h"
#include "Common/WorkingDirectory.h"

namespace rts
{

Bool WorkingDirectory::s_hasSetWorkingDirectory = FALSE;
Char WorkingDirectory::s_startupWorkingDirectory[_MAX_PATH] = "";

struct WorkingDirectoryInitializer
{
	WorkingDirectoryInitializer()
	{
		WorkingDirectory::saveStartupWorkingDirectory();
	}
};

// Request capture at startup, even if no setter is called.
static WorkingDirectoryInitializer s_workingDirectoryInitializer;

Bool WorkingDirectory::saveStartupWorkingDirectory()
{
	// An earlier static constructor may call a setter before our initializer runs.
	// Cache the first capture, including failure, without logging or allocating.
	static const Bool success = SystemFiles::getCurrentDirectory(s_startupWorkingDirectory, ARRAY_SIZE(s_startupWorkingDirectory));
	return success;
}

Bool WorkingDirectory::setWorkingDirectory(const char *path)
{
	if (path == nullptr || path[0] == '\0')
	{
		DEBUG_LOG(("Cannot set an empty working directory"));
		return FALSE;
	}

	if (!SystemFiles::setCurrentDirectory(path))
	{
		DEBUG_LOG(("Failed to set working directory to '%s'", path));
		return FALSE;
	}

	s_hasSetWorkingDirectory = TRUE;
	return TRUE;
}

Bool WorkingDirectory::setStartupWorkingDirectory()
{
	if (!saveStartupWorkingDirectory())
	{
		DEBUG_LOG(("Startup working directory is unavailable"));
		return FALSE;
	}
	return setWorkingDirectory(s_startupWorkingDirectory);
}

Bool WorkingDirectory::setExecutableWorkingDirectory()
{
	saveStartupWorkingDirectory();

	Char buffer[_MAX_PATH];
	if (!SystemProcess::getExecutablePath(buffer, ARRAY_SIZE(buffer)))
	{
		DEBUG_LOG(("Failed to get executable path for working directory"));
		return FALSE;
	}

	Char *pEnd = getLastPathSeparator(buffer);
	if (pEnd == nullptr)
	{
		DEBUG_LOG(("Executable path has no directory: '%s'", buffer));
		return FALSE;
	}
	// TheSuperHackers @bugfix For "C:\game.exe", retain "C:\" as the directory.
	// Removing the backslash leaves "C:", which refers to that drive's current directory.
	pEnd[1] = '\0';

	return setWorkingDirectory(buffer);
}

Bool WorkingDirectory::setCustomWorkingDirectory(const char *path)
{
	saveStartupWorkingDirectory();
	return setWorkingDirectory(path);
}

Bool WorkingDirectory::hasSetWorkingDirectory()
{
	return s_hasSetWorkingDirectory;
}

} // namespace rts
