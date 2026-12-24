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
	return TRUE;
}

void BroadcastReceiver::close()
{
}

Int BroadcastReceiver::read(UnsignedByte *buffer, Int size, sockaddr_in *from)
{
	return 0;
}
