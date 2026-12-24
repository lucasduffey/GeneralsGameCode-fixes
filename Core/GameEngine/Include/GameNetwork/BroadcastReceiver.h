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

#include <Utility/socket_compat.h>

#include "Lib/BaseType.h"

// Receives the broadcasts for a UDP socket that is bound to the address of one network interface.
//
// On Windows such a socket gets the broadcasts of its interface by itself, so there is nothing to do.
// Everywhere else it only gets what is sent to exactly its own address, so this listens with sockets of its own.
class BroadcastReceiver
{
public:
	BroadcastReceiver();
	~BroadcastReceiver();

	// Takes the address and the port that the other socket is bound to, in host byte order.
	Bool open(UnsignedInt ip, UnsignedShort port);
	void close();

	// Does not wait. Returns the size of the broadcast, or 0 when there is none.
	Int read(UnsignedByte *buffer, Int size, sockaddr_in *from);

private:
	BroadcastReceiver(const BroadcastReceiver&);
	BroadcastReceiver& operator=(const BroadcastReceiver&);

	enum { MAX_SOCKETS = 2 };

	SOCKET m_sockets[MAX_SOCKETS];
	Int m_socketCount;
	UnsignedInt m_network; // In host byte order, like the mask.
	UnsignedInt m_networkMask;
};
