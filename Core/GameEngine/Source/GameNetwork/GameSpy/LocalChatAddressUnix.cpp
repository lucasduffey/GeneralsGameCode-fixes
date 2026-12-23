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

#include "GameNetwork/GameSpy/PeerDefs.h"

#include <Utility/socket_compat.h>

Bool GetLocalChatConnectionAddress(AsciiString serverName, UnsignedShort serverPort, UnsignedInt& localIP)
{
	const hostent* host = gethostbyname(serverName.str());
	if (host == nullptr || host->h_addrtype != AF_INET || host->h_addr_list[0] == nullptr)
	{
		DEBUG_LOG(("GetLocalChatConnectionAddress - cannot find '%s'", serverName.str()));
		return FALSE;
	}

	sockaddr_in address = {};
	address.sin_family = AF_INET;
	address.sin_port = htons(serverPort);
	memcpy(&address.sin_addr, host->h_addr_list[0], sizeof(address.sin_addr));

	const SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);
	if (sock == INVALID_SOCKET)
		return FALSE;

	// Connecting a datagram socket sends nothing. It only selects the local address that reaches the server.
	socket_length_t length = sizeof(address);
	const Bool success = connect(sock, (const sockaddr*)&address, sizeof(address)) == 0
		&& getsockname(sock, (sockaddr*)&address, &length) == 0;
	closesocket(sock);

	if (success)
		localIP = address.sin_addr.s_addr; // Network byte order, like on Windows.
	return success;
}
