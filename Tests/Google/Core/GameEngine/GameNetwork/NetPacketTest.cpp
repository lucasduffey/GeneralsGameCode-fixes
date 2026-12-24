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
#include "GameNetwork/GameInfo.h"
#include "GameNetwork/LANAPI.h"
#include "GameNetwork/NetCommandMsg.h"
#include "GameNetwork/NetCommandRef.h"
#include "GameNetwork/NetPacket.h"

#include <string>

// Players on Windows, macOS and Linux only understand each other when all of them send the same bytes.
// So the expected bytes are written down here, and this test runs on every platform.

namespace
{

std::string toHex(const UnsignedByte* data, Int size)
{
	static const char digits[] = "0123456789abcdef";
	std::string text;
	for (Int i = 0; i < size; ++i)
	{
		text += digits[data[i] >> 4];
		text += digits[data[i] & 15];
	}
	return text;
}

template <typename T>
T* prepare(T* command)
{
	command->setExecutionFrame(0x01020304);
	command->setPlayerID(5);
	command->setID(0x0607);
	return command;
}

// Returns the bytes that are sent for the command. Also reads them back, and expects the same bytes from what was read.
std::string send(NetCommandMsg* command)
{
	NetCommandRef* reference = NEW_NETCOMMANDREF(command);
	reference->setRelay(0x81);
	command->detach();

	NetPacket packet;
	EXPECT_TRUE(packet.addCommand(reference));
	deleteInstance(reference);
	const std::string sent = toHex(packet.getData(), packet.getLength());

	TransportMessage message;
	memset(&message, 0, sizeof(message));
	message.length = packet.getLength();
	memcpy(message.data, packet.getData(), packet.getLength());
	NetPacket received(message);
	NetCommandList* commands = received.getCommandList();
	NetCommandRef* first = commands->getFirstMessage();
	EXPECT_NE(first, nullptr);
	if (first != nullptr)
	{
		NetPacket again;
		EXPECT_TRUE(again.addCommand(first));
		EXPECT_EQ(toHex(again.getData(), again.getLength()), sent);
	}
	deleteInstance(commands);
	return sent;
}

}

// A command of the game needs the players of a running match, so this only checks what its arguments take in a packet.
TEST(NetPacket, ArgumentsOfGameCommandsHaveTheSameSizesEverywhere)
{
	EXPECT_EQ(sizeof(GameMessageArgumentType().integer), 4u);
	EXPECT_EQ(sizeof(GameMessageArgumentType().real), 4u);
	EXPECT_EQ(sizeof(GameMessageArgumentType().boolean), 1u);
	EXPECT_EQ(sizeof(GameMessageArgumentType().objectID), 4u);
	EXPECT_EQ(sizeof(GameMessageArgumentType().drawableID), 4u);
	EXPECT_EQ(sizeof(GameMessageArgumentType().teamID), 4u);
	EXPECT_EQ(sizeof(GameMessageArgumentType().location), 12u);
	EXPECT_EQ(sizeof(GameMessageArgumentType().pixel), 8u);
	EXPECT_EQ(sizeof(GameMessageArgumentType().pixelRegion), 16u);
	EXPECT_EQ(sizeof(GameMessageArgumentType().timestamp), 4u);
	EXPECT_EQ(sizeof(GameMessageArgumentType().wChar), 2u);
}

TEST(NetPacket, FrameCommandsHaveTheSameBytesEverywhere)
{
	NetFrameCommandMsg* frame = prepare(newInstance(NetFrameCommandMsg));
	frame->setCommandCount(0x0809);
	EXPECT_EQ(send(frame), "5403528146040302015005430706440908");

	NetRunAheadMetricsCommandMsg* metrics = prepare(newInstance(NetRunAheadMetricsCommandMsg));
	metrics->setAverageLatency(0.25f);
	metrics->setAverageFps(30);
	EXPECT_EQ(send(metrics), "540652815005430706440000803e1e00");

	NetRunAheadCommandMsg* runAhead = prepare(newInstance(NetRunAheadCommandMsg));
	runAhead->setRunAhead(0x0A0B);
	runAhead->setFrameRate(30);
	EXPECT_EQ(send(runAhead), "5407528146040302015005430706440b0a1e");

	NetFrameResendRequestCommandMsg* resend = prepare(newInstance(NetFrameResendRequestCommandMsg));
	resend->setFrameToResend(0x0C0D0E0F);
	EXPECT_EQ(send(resend), "5415528146040302015005430706440f0e0d0c");

	NetAckBothCommandMsg* ack = prepare(newInstance(NetAckBothCommandMsg));
	ack->setCommandID(0x1011);
	ack->setOriginalPlayerID(3);
	EXPECT_EQ(send(ack), "500544111003");
}

TEST(NetPacket, PlayerCommandsHaveTheSameBytesEverywhere)
{
	NetPlayerLeaveCommandMsg* leave = prepare(newInstance(NetPlayerLeaveCommandMsg));
	leave->setLeavingPlayerID(4);
	EXPECT_EQ(send(leave), "54055281460403020150054307064404");

	NetDestroyPlayerCommandMsg* destroy = prepare(newInstance(NetDestroyPlayerCommandMsg));
	destroy->setPlayerIndex(0x12131415);
	EXPECT_EQ(send(destroy), "54085281460403020150054307064415141312");

	NetProgressCommandMsg* progress = prepare(newInstance(NetProgressCommandMsg));
	progress->setPercentage(77);
	EXPECT_EQ(send(progress), "540e52815005444d");

	EXPECT_EQ(send(prepare(newInstance(NetKeepAliveCommandMsg))), "54095281500544");
	EXPECT_EQ(send(prepare(newInstance(NetLoadCompleteCommandMsg))), "540f5281500543070644");
	EXPECT_EQ(send(prepare(newInstance(NetTimeOutGameStartCommandMsg))), "54105281500543070644");

	NetChatCommandMsg* chat = prepare(newInstance(NetChatCommandMsg));
	const WideChar text[] = { 'H', 'i', ' ', 0x20AC, 0 };
	chat->setText(UnicodeString(text));
	chat->setPlayerMask(0x7F);
	EXPECT_EQ(send(chat), "540b5281460403020150054307064404480069002000ac207f000000");
}

TEST(NetPacket, DisconnectCommandsHaveTheSameBytesEverywhere)
{
	EXPECT_EQ(send(prepare(newInstance(NetDisconnectKeepAliveCommandMsg))), "54175281500544");
	EXPECT_EQ(send(prepare(newInstance(NetPacketRouterQueryCommandMsg))), "54195281500544");
	EXPECT_EQ(send(prepare(newInstance(NetPacketRouterAckCommandMsg))), "541a5281500544");

	NetDisconnectPlayerCommandMsg* player = prepare(newInstance(NetDisconnectPlayerCommandMsg));
	player->setDisconnectSlot(6);
	player->setDisconnectFrame(0x16171819);
	EXPECT_EQ(send(player), "541852815005430706440619181716");

	NetDisconnectVoteCommandMsg* vote = prepare(newInstance(NetDisconnectVoteCommandMsg));
	vote->setSlot(2);
	vote->setVoteFrame(0x1A1B1C1D);
	EXPECT_EQ(send(vote), "541b5281500543070644021d1c1b1a");

	NetDisconnectChatCommandMsg* chat = prepare(newInstance(NetDisconnectChatCommandMsg));
	const WideChar text[] = { 'o', 'k', 0 };
	chat->setText(UnicodeString(text));
	EXPECT_EQ(send(chat), "540a5281500544026f006b00");

	NetDisconnectFrameCommandMsg* frame = prepare(newInstance(NetDisconnectFrameCommandMsg));
	frame->setDisconnectFrame(0x1E1F2021);
	EXPECT_EQ(send(frame), "541c5281460403020150054307064421201f1e");

	NetDisconnectScreenOffCommandMsg* screenOff = prepare(newInstance(NetDisconnectScreenOffCommandMsg));
	screenOff->setNewFrame(0x22232425);
	EXPECT_EQ(send(screenOff), "541d5281460403020150054307064425242322");
}

TEST(NetPacket, FileCommandsHaveTheSameBytesEverywhere)
{
	UnsignedByte data[] = { 1, 2, 3 };

	NetFileCommandMsg* file = prepare(newInstance(NetFileCommandMsg));
	file->setPortableFilename("Maps\\a.map");
	NetCommandDataChunk fileData(ARRAY_SIZE(data));
	memcpy(fileData.data(), data, sizeof(data));
	file->setFileData(fileData);
	EXPECT_EQ(send(file), "541252815005430706444d6170735c612e6d61700003000000010203");

	NetFileAnnounceCommandMsg* announce = prepare(newInstance(NetFileAnnounceCommandMsg));
	announce->setPortableFilename("Maps\\a.map");
	announce->setFileID(0x2627);
	announce->setPlayerMask(0x0F);
	EXPECT_EQ(send(announce), "541352815005430706444d6170735c612e6d61700027260f");

	NetFileProgressCommandMsg* progress = prepare(newInstance(NetFileProgressCommandMsg));
	progress->setFileID(0x2627);
	progress->setProgress(50);
	EXPECT_EQ(send(progress), "54145281500543070644272632000000");

	NetWrapperCommandMsg* wrapper = prepare(newInstance(NetWrapperCommandMsg));
	NetCommandDataChunk wrapperData(ARRAY_SIZE(data));
	memcpy(wrapperData.data(), data, sizeof(data));
	wrapper->setData(wrapperData);
	wrapper->setChunkNumber(1);
	wrapper->setNumChunks(2);
	wrapper->setTotalDataLength(6);
	wrapper->setDataOffset(3);
	wrapper->setWrappedCommandID(0x2829);
	EXPECT_EQ(send(wrapper), "5411528150054307064429280100000002000000060000000300000003000000010203");
}

// The lobby sends this structure as it is in memory.
TEST(LANMessage, HasTheSameLayoutEverywhere)
{
	EXPECT_EQ(sizeof(TransportMessageHeader), 6u);
	EXPECT_EQ(sizeof(LANMessage), 471u);
	EXPECT_EQ(offsetof(LANMessage, name), 4u);
	EXPECT_EQ(offsetof(LANMessage, userName), 30u);
	EXPECT_EQ(offsetof(LANMessage, hostName), 32u);
	EXPECT_EQ(offsetof(LANMessage, GameInfo), 34u);
	EXPECT_EQ(offsetof(LANMessage, GameInfo.inProgress), 68u);
	EXPECT_EQ(offsetof(LANMessage, GameInfo.options), 69u);
	EXPECT_EQ(offsetof(LANMessage, GameInfo.isDirectConnect), 470u);
	EXPECT_EQ(offsetof(LANMessage, PlayerInfo.playerName), 38u);
	EXPECT_EQ(offsetof(LANMessage, GameToJoin.serial), 46u);
	EXPECT_EQ(offsetof(LANMessage, GameJoined.slotPosition), 76u);
	EXPECT_EQ(offsetof(LANMessage, GameNotJoined.reason), 76u);
	EXPECT_EQ(offsetof(LANMessage, MapStatus.hasMap), 72u);
	EXPECT_EQ(offsetof(LANMessage, Chat.message), 72u);
	EXPECT_EQ(offsetof(LANMessage, GameOptions.options), 34u);
}
