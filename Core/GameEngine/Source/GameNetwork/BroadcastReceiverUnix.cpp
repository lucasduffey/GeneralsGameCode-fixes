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

#include "GameNetwork/BroadcastReceiver.h"

#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>

// All games on this computer listen to the same broadcast address, so it is shared.
static SOCKET openSharedSocket(UnsignedInt ip, UnsignedShort port)
{
	const SOCKET handle = socket(AF_INET, SOCK_DGRAM, 0);
	if (handle == INVALID_SOCKET)
		return INVALID_SOCKET;

	const int enabled = 1;
	setsockopt(handle, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));
#ifdef __APPLE__
	// Here SO_REUSEADDR does not cover two sockets with the same address.
	setsockopt(handle, SOL_SOCKET, SO_REUSEPORT, &enabled, sizeof(enabled));
#endif

	sockaddr_in address;
	memset(&address, 0, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_port = htons(port);
	address.sin_addr.s_addr = htonl(ip);

	const int flags = fcntl(handle, F_GETFL, 0);
	if (flags == -1
		|| fcntl(handle, F_SETFL, flags | O_NONBLOCK) == -1
		|| bind(handle, (const sockaddr*)&address, sizeof(address)) == SOCKET_ERROR)
	{
		const int error = errno;
		closesocket(handle);
		errno = error;
		return INVALID_SOCKET;
	}
	return handle;
}

static UnsignedInt getAddress(const sockaddr* address)
{
	return ntohl(((const sockaddr_in*)address)->sin_addr.s_addr);
}

BroadcastReceiver::BroadcastReceiver() :
	m_socketCount(0),
	m_network(0),
	m_networkMask(0)
{
}

BroadcastReceiver::~BroadcastReceiver()
{
	close();
}

Bool BroadcastReceiver::open(UnsignedInt ip, UnsignedShort port)
{
	close();

	// A socket that is bound to no address in particular gets the broadcasts by itself.
	if (ip == INADDR_ANY)
		return TRUE;

	UnsignedInt networkBroadcast = INADDR_BROADCAST;
	m_networkMask = 0;
	ifaddrs* interfaces = nullptr;
	if (getifaddrs(&interfaces) == 0)
	{
		for (const ifaddrs* it = interfaces; it != nullptr; it = it->ifa_next)
		{
			if (it->ifa_addr == nullptr || it->ifa_addr->sa_family != AF_INET || it->ifa_netmask == nullptr)
				continue;

			// Every address of the loopback network belongs to this computer, but only one of them is listed.
			const UnsignedInt mask = getAddress(it->ifa_netmask);
			const Bool isLoopback = (it->ifa_flags & IFF_LOOPBACK) != 0;
			if (isLoopback ? (getAddress(it->ifa_addr) & mask) != (ip & mask) : getAddress(it->ifa_addr) != ip)
				continue;

			m_networkMask = mask;
			if ((it->ifa_flags & IFF_BROADCAST) != 0 && it->ifa_broadaddr != nullptr)
				networkBroadcast = getAddress(it->ifa_broadaddr);
			break;
		}
		freeifaddrs(interfaces);
	}
	m_network = ip & m_networkMask;

	// Linux delivers a broadcast to the sockets that are bound to the broadcast address. Apple's systems refuse that
	// address. There, a socket without an address gets the broadcasts, next to the one with the address of the interface.
	SOCKET handle = openSharedSocket(INADDR_BROADCAST, port);
	if (handle != INVALID_SOCKET)
	{
		m_sockets[m_socketCount++] = handle;

		// Some systems replace the general broadcast address with that of the network when they send.
		if (networkBroadcast != INADDR_BROADCAST)
		{
			handle = openSharedSocket(networkBroadcast, port);
			if (handle != INVALID_SOCKET)
				m_sockets[m_socketCount++] = handle;
		}
	}
	else if (errno == EADDRNOTAVAIL)
	{
		handle = openSharedSocket(INADDR_ANY, port);
		if (handle != INVALID_SOCKET)
			m_sockets[m_socketCount++] = handle;
	}

	DEBUG_ASSERTLOG(m_socketCount > 0, ("BroadcastReceiver::open - Can't listen on port %d; errno is %d", port, errno));
	return m_socketCount > 0;
}

void BroadcastReceiver::close()
{
	for (Int i = 0; i < m_socketCount; ++i)
		::closesocket(m_sockets[i]);
	m_socketCount = 0;
}

Int BroadcastReceiver::read(UnsignedByte *buffer, Int size, sockaddr_in *from)
{
	for (Int i = 0; i < m_socketCount; ++i)
	{
		for (;;)
		{
			sockaddr_in sender;
			socklen_t senderSize = sizeof(sender);
			const Int received = (Int)recvfrom(m_sockets[i], buffer, size, 0, (sockaddr*)&sender, &senderSize);
			if (received < 0)
				break;

			// These sockets hear all networks of this computer, but the game plays on one of them.
			if (received == 0 || (ntohl(sender.sin_addr.s_addr) & m_networkMask) != m_network)
				continue;

			if (from != nullptr)
				*from = sender;
			return received;
		}
	}
	return 0;
}
