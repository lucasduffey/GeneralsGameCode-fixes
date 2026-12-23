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

#include "Common/PrecisionClock.h"
#include "GameNetwork/GameSpy/Ping.h"

#include <Utility/socket_compat.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <poll.h>
#include <algorithm>
#include <atomic>

namespace
{

enum { ICMP_HEADER_SIZE = 8, PING_DATA_SIZE = 32 };

UnsignedShort getInternetChecksum(const UnsignedByte* data, size_t size)
{
	UnsignedInt sum = 0;
	for (size_t i = 0; i + 1 < size; i += 2)
		sum += (data[i] << 8) | data[i + 1];
	while (sum >> 16)
		sum = (sum & 0xffff) + (sum >> 16);
	return (UnsignedShort)~sum;
}

// macOS puts the IP header in front of the reply, Linux does not.
const UnsignedByte* findEchoReply(const UnsignedByte* data, size_t size)
{
	if (size >= sizeof(ip) && (data[0] >> 4) == 4)
	{
		const size_t headerSize = (data[0] & 0x0f) * 4;
		if (headerSize > size)
			return nullptr;
		data += headerSize;
		size -= headerSize;
	}
	return size >= ICMP_HEADER_SIZE && data[0] == ICMP_ECHOREPLY ? data : nullptr;
}

} // namespace

Int sendPing(UnsignedInt IP, Int timeout)
{
	// This kind of socket lets normal users send pings. Linux can be set up to refuse it.
	const SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP);
	if (sock == INVALID_SOCKET)
	{
		DEBUG_LOG(("sendPing - cannot create the socket, error %d", errno));
		return -1;
	}

	static std::atomic<UnsignedShort> s_nextSequence;
	const UnsignedShort sequence = s_nextSequence++;

	UnsignedByte request[ICMP_HEADER_SIZE + PING_DATA_SIZE] = { ICMP_ECHO };
	request[6] = (UnsignedByte)(sequence >> 8);
	request[7] = (UnsignedByte)sequence;
	for (Int i = 0; i < PING_DATA_SIZE; ++i)
		request[ICMP_HEADER_SIZE + i] = (UnsignedByte)(' ' + i);
	const UnsignedShort checksum = getInternetChecksum(request, sizeof(request));
	request[2] = (UnsignedByte)(checksum >> 8);
	request[3] = (UnsignedByte)checksum;

	sockaddr_in address = {};
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = IP;

	Int pingTime = -1;
	const Int64 startTime = PrecisionClock::getTicks();
	if (sendto(sock, request, sizeof(request), 0, (const sockaddr*)&address, sizeof(address)) == (ssize_t)sizeof(request))
	{
		while (pingTime < 0)
		{
			const Int elapsed = (Int)((PrecisionClock::getTicks() - startTime) * 1000 / PrecisionClock::getTicksPerSecond());
			pollfd waitFor = { sock, POLLIN, 0 };
			if (elapsed >= timeout || poll(&waitFor, 1, timeout - elapsed) <= 0)
				break;

			UnsignedByte buffer[1024];
			sockaddr_in from = {};
			socket_length_t fromLength = sizeof(from);
			const ssize_t size = recvfrom(sock, buffer, sizeof(buffer), 0, (sockaddr*)&from, &fromLength);
			if (size < 0)
				break;

			// On macOS the socket can also get the replies to the pings of other programs.
			const UnsignedByte* reply = findEchoReply(buffer, size);
			if (reply != nullptr && from.sin_addr.s_addr == IP && reply[6] == request[6] && reply[7] == request[7])
			{
				const Int64 ticks = PrecisionClock::getTicks() - startTime;
				pingTime = std::min<Int>((Int)(ticks * 1000 / PrecisionClock::getTicksPerSecond()), timeout);
			}
		}
	}

	closesocket(sock);
	return pingTime;
}
