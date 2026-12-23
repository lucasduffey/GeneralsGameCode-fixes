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

#pragma once

// Finds the internet address of a host by its name on another thread, because that can take many seconds.
class AsyncHostLookupClass
{
public:
	enum StatusType
	{
		IDLE, // Not started or cancelled
		IN_PROGRESS,
		FAILED,
		SUCCEEDED
	};

	AsyncHostLookupClass();
	~AsyncHostLookupClass();

	// Cancels a previous lookup and starts a new one. Returns false when the thread cannot start.
	bool Start(const char *host_name);

	// Goes back to idle at once. The thread of an unfinished lookup ends by itself later.
	void Cancel();

	StatusType Get_Status() const;

	// The IPv4 address in network byte order. Only valid after the lookup succeeded.
	unsigned int Get_Address() const;

private:
	AsyncHostLookupClass(const AsyncHostLookupClass &);
	AsyncHostLookupClass &operator=(const AsyncHostLookupClass &);

	struct LookupStruct *Lookup;
};
