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

#include "GameNetwork/IPEnumeration.h"

#include <ifaddrs.h>
#include <net/if.h>

// The host name often leads to the loopback address only, so this asks the network interfaces.
// Like on Windows, the loopback address is only used when there is no other.
Bool IPEnumeration::addHostIPs()
{
	ifaddrs* interfaces = nullptr;
	if (getifaddrs(&interfaces) != 0)
	{
		DEBUG_LOG(("Failed call to getifaddrs; errno is %d", errno));
		return FALSE;
	}

	Bool found = FALSE;
	for (Int pass = 0; pass < 2 && !found; ++pass)
	{
		const Bool wantLoopback = pass == 1;
		for (const ifaddrs* it = interfaces; it != nullptr; it = it->ifa_next)
		{
			if (it->ifa_addr == nullptr || it->ifa_addr->sa_family != AF_INET || (it->ifa_flags & IFF_UP) == 0)
				continue;
			if (((it->ifa_flags & IFF_LOOPBACK) != 0) != wantLoopback)
				continue;

			UnsignedByte ip[4];
			memcpy(ip, &((const sockaddr_in*)it->ifa_addr)->sin_addr, sizeof(ip));
			addNewIP(ip[0], ip[1], ip[2], ip[3]);
			found = TRUE;
		}
	}

	freeifaddrs(interfaces);
	return found;
}
