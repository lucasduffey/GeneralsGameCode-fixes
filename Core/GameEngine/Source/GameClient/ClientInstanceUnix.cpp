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

#include "PreRTS.h"
#include "GameClient/ClientInstance.h"

#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace rts
{

bool ClientInstance::acquireLock(const char* name)
{
	// The user id keeps the users of a shared temporary directory apart.
	const char* directory = getenv("TMPDIR");
	AsciiString path;
	path.format("%s/%s-%u.lock", directory && *directory ? directory : "/tmp", name, (UnsignedInt)getuid());

	const int file = open(path.str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (file == -1)
	{
		// Without a lock file, no other instance can be detected. Windows runs the game as well when it cannot create the mutex.
		DEBUG_LOG(("ClientInstance::acquireLock - cannot open '%s', error %d", path.str(), errno));
		return true;
	}

	if (flock(file, LOCK_EX | LOCK_NB) == -1)
	{
		const bool isTaken = errno == EWOULDBLOCK;
		close(file);
		return !isTaken;
	}

	// The file stays open until the process ends.
	s_isInitialized = true;
	return true;
}

} // namespace rts
