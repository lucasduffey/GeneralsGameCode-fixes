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

#include <gtest/gtest.h>

#include "Common/INI.h"
#include "Common/GameMemory.h"
#include "GameNetwork/IPEnumeration.h"
#include "GameNetwork/LANAPI.h"
#include "GameNetwork/Transport.h"
#include "GameNetwork/udp.h"

#include <chrono>
#include <memory>
#include <string>
#include <thread>

namespace
{

const UnsignedShort LOBBY_PORT = 28086;

class UDPTest : public testing::Test
{
protected:
	void SetUp() override
	{
		EnumeratedIP* ip = m_ips.getAddresses();
		if (ip == nullptr)
			GTEST_SKIP() << "This computer has no network";
		m_ip = ip->getIP();
	}

	static std::string read(UDP& socket, sockaddr_in* from = nullptr)
	{
		sockaddr_in sender;
		unsigned char buffer[64];
		for (Int tries = 0; tries < 50; ++tries)
		{
			const Int size = socket.Read(buffer, sizeof(buffer), from != nullptr ? from : &sender);
			if (size != 0)
				return size > 0 ? std::string((const char*)buffer, size) : "error";
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		return "";
	}

	static Int write(UDP& socket, const std::string& text, UnsignedInt ip, UnsignedShort port)
	{
		return socket.Write((const unsigned char*)text.data(), (UnsignedInt)text.size(), ip, port);
	}

	IPEnumeration m_ips;
	UnsignedInt m_ip = 0;
};

}

TEST_F(UDPTest, SocketWithAnAddressReceivesBroadcasts)
{
	UDP lobby, player;
	ASSERT_EQ(lobby.Bind(m_ip, LOBBY_PORT), UDP::OK);
	ASSERT_TRUE(lobby.AllowBroadcasts(TRUE));
	ASSERT_EQ(player.Bind(m_ip, LOBBY_PORT + 1), UDP::OK);
	ASSERT_TRUE(player.AllowBroadcasts(TRUE));

	ASSERT_EQ(write(player, "anyone there?", INADDR_BROADCAST, LOBBY_PORT), 13);

	sockaddr_in from;
	EXPECT_EQ(read(lobby, &from), "anyone there?");
	EXPECT_EQ(ntohl(from.sin_addr.s_addr), m_ip);
	EXPECT_EQ(ntohs(from.sin_port), LOBBY_PORT + 1);
	EXPECT_EQ(read(lobby), "") << "It came twice";

	// What is sent to one player still arrives, once.
	ASSERT_EQ(write(player, "you", m_ip, LOBBY_PORT), 3);
	EXPECT_EQ(read(lobby), "you");
	EXPECT_EQ(read(lobby), "");
}

TEST_F(UDPTest, SocketWithoutAnAddressReceivesBroadcastsOnce)
{
	UDP lobby, player;
	ASSERT_EQ(lobby.Bind((UnsignedInt)INADDR_ANY, LOBBY_PORT), UDP::OK);
	ASSERT_TRUE(lobby.AllowBroadcasts(TRUE));
	ASSERT_EQ(player.Bind(m_ip, LOBBY_PORT + 1), UDP::OK);
	ASSERT_TRUE(player.AllowBroadcasts(TRUE));

	ASSERT_EQ(write(player, "hello", INADDR_BROADCAST, LOBBY_PORT), 5);
	EXPECT_EQ(read(lobby), "hello");
	EXPECT_EQ(read(lobby), "");
}

TEST_F(UDPTest, AddressAndPortBelongToOneSocket)
{
	UDP first, second;
	ASSERT_EQ(first.Bind(m_ip, LOBBY_PORT), UDP::OK);
	ASSERT_TRUE(first.AllowBroadcasts(TRUE));
	EXPECT_NE(second.Bind(m_ip, LOBBY_PORT), UDP::OK);
}

TEST_F(UDPTest, PortIsFreeAgainAfterwards)
{
	for (Int i = 0; i < 3; ++i)
	{
		UDP lobby;
		ASSERT_EQ(lobby.Bind(m_ip, LOBBY_PORT), UDP::OK);
		ASSERT_TRUE(lobby.AllowBroadcasts(TRUE));
	}
}

#ifdef __linux__
// Every game on the same computer has its own loopback address, see IPEnumeration. Other systems have one such address.
TEST(UDP, GamesOnOneComputerHearEachOther)
{
	const UnsignedInt loopback = 0x7F000000;
	std::unique_ptr<Transport> games[3];
	for (UnsignedInt i = 0; i < 3; ++i)
	{
		games[i].reset(NEW Transport);
		ASSERT_TRUE(games[i]->init(loopback + i + 2, LOBBY_PORT));
		ASSERT_TRUE(games[i]->allowBroadcasts(true));
	}

	LANMessage message;
	memset(&message, 0, sizeof(message));
	message.messageType = LANMessage::MSG_LOBBY_ANNOUNCE;
	ASSERT_TRUE(games[0]->queueSend(INADDR_BROADCAST, LOBBY_PORT, (const UnsignedByte*)&message, sizeof(message)));
	ASSERT_TRUE(games[0]->update());

	// The buffers are packed, so their numbers can't be passed to the checks as references.
	for (Int i = 1; i < 3; ++i)
	{
		SCOPED_TRACE(i);
		for (Int tries = 0; tries < 50 && games[i]->m_inBuffer[0].length == 0; ++tries)
		{
			games[i]->update();
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
		}
		ASSERT_EQ((Int)games[i]->m_inBuffer[0].length, (Int)sizeof(message));
		EXPECT_EQ((UnsignedInt)games[i]->m_inBuffer[0].addr, loopback + 2);
		EXPECT_EQ(memcmp(games[i]->m_inBuffer[0].data, &message, sizeof(message)), 0);
		EXPECT_EQ((Int)games[i]->m_inBuffer[1].length, 0);
	}
}
#endif
