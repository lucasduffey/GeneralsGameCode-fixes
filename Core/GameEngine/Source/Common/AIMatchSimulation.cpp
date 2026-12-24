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

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/AIMatchSimulation.h"

#include "Common/FileSystem.h"
#include "Common/GameEngine.h"
#include "Common/GameState.h"
#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "Common/MultiplayerSettings.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/RandomValue.h"
#include "Common/Recorder.h"
#include "Common/SystemFiles.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "GameClient/ChallengeGenerals.h"
#include "GameClient/MapUtil.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/VictoryConditions.h"
#include "GameNetwork/GameInfo.h"


namespace
{
struct AIMatchPlayer
{
	AIMatchPlayer() : state(SLOT_MED_AI), playerTemplate(PLAYERTEMPLATE_RANDOM), startPos(-1) {}

	SlotState state;
	Int playerTemplate;
	Int startPos;
};

struct AIMatchResult
{
	AIMatchResult() : isOver(FALSE), endFrame(0)
	{
		for (Int i = 0; i < MAX_SLOTS; ++i)
			isWinner[i] = FALSE;
	}

	Bool isOver;
	UnsignedInt endFrame;
	Bool isWinner[MAX_SLOTS];
};

const char *getDifficultyName(SlotState state)
{
	switch (state)
	{
	case SLOT_EASY_AI: return "Easy";
	case SLOT_MED_AI: return "Medium";
	case SLOT_BRUTAL_AI: return "Hard";
	default: return "None";
	}
}

AsciiString getPlayerTemplateName(Int playerTemplate)
{
	if (playerTemplate >= 0 && playerTemplate < ThePlayerTemplateStore->getPlayerTemplateCount())
	{
		const PlayerTemplate *pt = ThePlayerTemplateStore->getNthPlayerTemplate(playerTemplate);
		if (pt != nullptr)
			return pt->getName();
	}
	return "Random";
}

// Resolves "Tournament Desert" and "Maps\Tournament Desert\Tournament Desert.map" to the name that the map cache uses.
AsciiString resolveMapName(const AsciiString &name)
{
	AsciiString mapName = name;
	if (!mapName.endsWithNoCase(".map"))
	{
		mapName.format("Maps\\%s\\%s.map", name.str(), name.str());
	}
	mapName.toLower();
	return FileSystem::normalizePathSeparators(mapName);
}

// Returns true for the sides that the game lets a player pick in the skirmish menu, see PopulatePlayerTemplateComboBox.
Bool isPlayableTemplate(const PlayerTemplate *pt)
{
	// Sides without a starting building cannot play a skirmish. That excludes the observer and the civilians.
	if (pt == nullptr || pt->getStartingBuilding().isEmpty())
		return FALSE;

	// The game does not place the start units of locked Generals, see GameLogic::startNewGame.
	// Such a player would be defeated in the first frames.
	if (TheChallengeGenerals != nullptr)
	{
		const GeneralPersona *general = TheChallengeGenerals->getGeneralByTemplateName(pt->getName());
		if (general != nullptr && !general->isStartingEnabled())
			return FALSE;
	}

	return TRUE;
}

Bool parseFaction(const AsciiString &token, Int &playerTemplate)
{
	if (token.compareNoCase("Random") == 0)
	{
		playerTemplate = PLAYERTEMPLATE_RANDOM;
		return TRUE;
	}

	AsciiString prefixedToken = "Faction";
	prefixedToken.concat(token);

	for (Int i = 0; i < ThePlayerTemplateStore->getPlayerTemplateCount(); ++i)
	{
		const PlayerTemplate *pt = ThePlayerTemplateStore->getNthPlayerTemplate(i);
		if (!isPlayableTemplate(pt))
			continue;

		const AsciiString templateName = pt->getName();
		if (templateName.compareNoCase(token) == 0 || templateName.compareNoCase(prefixedToken) == 0)
		{
			playerTemplate = i;
			return TRUE;
		}
	}
	return FALSE;
}

Bool parseDifficulty(const AsciiString &token, SlotState &state)
{
	if (token.compareNoCase("Easy") == 0)
		state = SLOT_EASY_AI;
	else if (token.compareNoCase("Medium") == 0 || token.compareNoCase("Normal") == 0)
		state = SLOT_MED_AI;
	else if (token.compareNoCase("Hard") == 0 || token.compareNoCase("Brutal") == 0)
		state = SLOT_BRUTAL_AI;
	else
		return FALSE;
	return TRUE;
}

// Parses "Faction[:Difficulty[:StartPosition]]".
Bool parsePlayer(const AsciiString &description, Int numStartPositions, AIMatchPlayer &player)
{
	AsciiString remaining = description;
	AsciiString token;

	if (!remaining.nextToken(&token, ":") || !parseFaction(token, player.playerTemplate))
	{
		printf("Unknown faction in -aiplayer \"%s\". Playable factions are:\n Random\n", description.str());
		for (Int i = 0; i < ThePlayerTemplateStore->getPlayerTemplateCount(); ++i)
		{
			const PlayerTemplate *pt = ThePlayerTemplateStore->getNthPlayerTemplate(i);
			if (isPlayableTemplate(pt))
				printf(" %s\n", pt->getName().str());
		}
		return FALSE;
	}

	if (remaining.nextToken(&token, ":"))
	{
		if (!parseDifficulty(token, player.state))
		{
			printf("Unknown difficulty in -aiplayer \"%s\". Use Easy, Medium or Hard\n", description.str());
			return FALSE;
		}

		if (remaining.nextToken(&token, ":"))
		{
			char *end;
			const long startPos = strtol(token.str(), &end, 10);
			if (end == token.str() || *end != '\0' || startPos < 1 || startPos > numStartPositions)
			{
				printf("Invalid start position in -aiplayer \"%s\". The map has start positions 1 to %d\n",
					description.str(), numStartPositions);
				return FALSE;
			}
			player.startPos = static_cast<Int>(startPos) - 1;

			if (remaining.nextToken(&token, ":"))
			{
				printf("Too many fields in -aiplayer \"%s\"\n", description.str());
				return FALSE;
			}
		}
	}

	return TRUE;
}

// Sets up the skirmish game the same way the skirmish menu does: The local human is in slot 0,
// here always as an observer, and the computer players are in the slots after it.
Bool setupSkirmishGame(const AsciiString &mapName, const MapMetaData &mapData, const std::vector<AIMatchPlayer> &players)
{
	if (TheSkirmishGameInfo == nullptr)
	{
		TheSkirmishGameInfo = NEW SkirmishGameInfo;
	}
	else if (TheSkirmishGameInfo->isInGame())
	{
		TheSkirmishGameInfo->endGame();
	}

	TheSkirmishGameInfo->init();
	TheSkirmishGameInfo->clearSlotList();
	TheSkirmishGameInfo->reset();
	TheSkirmishGameInfo->setLocalIP(TheSkirmishGameInfo->getSlot(0)->getIP());
	TheSkirmishGameInfo->enterGame();

	GameSlot observerSlot;
	observerSlot.setState(SLOT_PLAYER, UnicodeString(UNITEXT("Observer")));
	observerSlot.setPlayerTemplate(PLAYERTEMPLATE_OBSERVER);
	TheSkirmishGameInfo->setSlot(0, observerSlot);

	for (size_t i = 0; i < players.size(); ++i)
	{
		// Every computer player is in no team, which makes all of them enemies of each other.
		GameSlot slot;
		slot.setState(players[i].state);
		slot.setPlayerTemplate(players[i].playerTemplate);
		slot.setStartPos(players[i].startPos);
		TheSkirmishGameInfo->setSlot(static_cast<Int>(i) + 1, slot);
	}

	TheSkirmishGameInfo->setMap(mapName);
	TheSkirmishGameInfo->setMapCRC(mapData.m_CRC);
	TheSkirmishGameInfo->setMapSize(mapData.m_filesize);
	TheSkirmishGameInfo->setSeed(TheGlobalData->m_aiMatchSeed);
#if !RTS_GENERALS
	// This is the starting cash that the skirmish menu uses by default. Generals has no starting cash option
	// and does not store it in the replay, so there it must stay at the default that GameInfo::reset has set.
	TheSkirmishGameInfo->setStartingCash(TheMultiplayerSettings->getDefaultStartingMoney());
#endif

	if (TheSkirmishGameInfo->getLocalSlotNum() != 0)
	{
		printf("Cannot set up the observer as local player\n");
		return FALSE;
	}

	return TRUE;
}

// Asks the victory conditions about every computer player. They decide a multiplayer or skirmish game for
// an observer the same way as for a player: The game is over when a single alliance is left.
void updateResult(AIMatchResult &result, size_t numPlayers)
{
	if (result.isOver)
		return;

	Bool isOver = FALSE;
	for (size_t i = 0; i < numPlayers; ++i)
	{
		const Int slotIndex = static_cast<Int>(i) + 1;
		Player *player = ThePlayerList->getPlayerFromSlotIndex(slotIndex);
		if (player == nullptr)
			continue;

		if (TheVictoryConditions->hasAchievedVictory(player))
		{
			result.isWinner[slotIndex] = TRUE;
			isOver = TRUE;
		}
		else if (TheVictoryConditions->hasBeenDefeated(player))
		{
			isOver = TRUE;
		}
	}

	if (isOver)
	{
		result.isOver = TRUE;
		result.endFrame = TheVictoryConditions->getEndFrame();
	}
}

// Prints what every computer player has achieved. The scores are gone when the game is cleared.
void printScores(size_t numPlayers)
{
	for (size_t i = 0; i < numPlayers; ++i)
	{
		const Int slotIndex = static_cast<Int>(i) + 1;
		Player *player = ThePlayerList->getPlayerFromSlotIndex(slotIndex);
		if (player == nullptr)
			continue;

		ScoreKeeper *score = player->getScoreKeeper();
		printf("AI Match Score: Player %d built %d units and %d buildings, destroyed %d units and %d buildings, earned %d money\n", slotIndex,
			score->getTotalUnitsBuilt(), score->getTotalBuildingsBuilt(),
			score->getTotalUnitsDestroyed(), score->getTotalBuildingsDestroyed(), score->getTotalMoneyEarned());

		printf("AI Match Built: Player %d", slotIndex);
		for (const ThingTemplate *thing = TheThingFactory->firstTemplate(); thing != nullptr; thing = thing->friend_getNextTemplate())
		{
			if (score->getTotalObjectsBuilt(thing) > 0)
				printf(" %s", thing->getName().str());
		}
		printf("\n");
	}
	fflush(stdout);
}

// Saves the match and goes on with what comes back from the disk. With a load name it goes on with that save instead,
// which can come from another system.
Bool saveAndLoad(const AsciiString &saveName, const AsciiString &loadName)
{
	const SaveResult saveResult = TheGameState->saveGame(saveName, UNITEXT("AI Match"), SAVE_FILE_TYPE_NORMAL);
	if (saveResult.saveCode != SC_OK)
	{
		printf("Cannot save \"%s\", error %d\n", saveName.str(), static_cast<int>(saveResult.saveCode));
		return FALSE;
	}
	printf("AI Match Save: %s\n", TheGameState->getFilePathInSaveDirectory(saveName).str());
	fflush(stdout);

	AvailableGameInfo gameInfo;
	gameInfo.filename = loadName.isEmpty() ? saveName : loadName;
	gameInfo.next = nullptr;
	gameInfo.prev = nullptr;

	SaveCode loadCode = SC_FILE_NOT_FOUND;
	if (TheGameState->doesSaveGameExist(gameInfo.filename))
	{
		// This throws when the file is not a save.
		try
		{
			TheGameState->getSaveGameInfoFromFile(gameInfo.filename, &gameInfo.saveGameInfo);
			loadCode = TheGameState->loadGame(gameInfo);
		}
		catch (...)
		{
			loadCode = SC_INVALID_DATA;
		}
	}
	if (loadCode != SC_OK || !TheGameLogic->isInGame())
	{
		printf("Cannot load \"%s\", error %d\n", gameInfo.filename.str(), static_cast<int>(loadCode));
		return FALSE;
	}

	printf("AI Match Loaded: Frame %u CRC %8.8X\n", TheGameLogic->getFrame(), TheGameLogic->getCRC(CRC_RECALC));
	fflush(stdout);
	return TRUE;
}

void printTimes(UnsignedInt frame, DWORD startTimeMillis)
{
	const UnsignedInt gameTimeSec = frame / LOGICFRAMES_PER_SECOND;
	const UnsignedInt realTimeSec = (GetTickCount() - startTimeMillis) / 1000;
	printf("Elapsed Time: %02u:%02u Game Time: %02u:%02u\n",
		realTimeSec / 60, realTimeSec % 60, gameTimeSec / 60, gameTimeSec % 60);
	fflush(stdout);
}
} // namespace


Bool AIMatchSimulation::isEnabled()
{
	return TheGlobalData != nullptr && TheGlobalData->m_aiMatchMap.isNotEmpty();
}

int AIMatchSimulation::simulateMatch()
{
	// Note that we use printf here because this is run from cmd.
	if (!TheGlobalData->m_headless)
	{
		printf("-aimatch requires headless mode\n");
		return EXITCODE_ERROR;
	}

	const AsciiString mapName = resolveMapName(TheGlobalData->m_aiMatchMap);
	const MapMetaData *mapData = TheMapCache->findMap(mapName);
	if (mapData == nullptr)
	{
		printf("Cannot find map \"%s\" (looked for \"%s\")\n", TheGlobalData->m_aiMatchMap.str(), mapName.str());
		return EXITCODE_ERROR;
	}
	if (!mapData->m_isMultiplayer)
	{
		printf("Map \"%s\" is not a skirmish map\n", mapName.str());
		return EXITCODE_ERROR;
	}

	const std::vector<AsciiString> &descriptions = TheGlobalData->m_aiMatchPlayers;
	// Slot 0 is taken by the observer.
	const Int maxComputerSlots = MAX_SLOTS - 1;
	const Int maxPlayers = std::min(mapData->m_numPlayers, maxComputerSlots);
	if (descriptions.size() < 2 || static_cast<Int>(descriptions.size()) > maxPlayers)
	{
		printf("-aimatch needs 2 to %d -aiplayer options on map \"%s\", but got %d\n",
			maxPlayers, mapName.str(), static_cast<Int>(descriptions.size()));
		return EXITCODE_ERROR;
	}

	// Start positions index arrays of MAX_SLOTS entries in the game start, whatever the map cache claims.
	const Int maxSlots = MAX_SLOTS;
	const Int numStartPositions = std::min(mapData->m_numPlayers, maxSlots);
	std::vector<AIMatchPlayer> players;
	size_t i;
	for (i = 0; i < descriptions.size(); ++i)
	{
		AIMatchPlayer player;
		if (!parsePlayer(descriptions[i], numStartPositions, player))
			return EXITCODE_ERROR;

		for (size_t j = 0; j < players.size(); ++j)
		{
			if (player.startPos >= 0 && player.startPos == players[j].startPos)
			{
				printf("Start position %d is used by more than one -aiplayer\n", player.startPos + 1);
				return EXITCODE_ERROR;
			}
		}
		players.push_back(player);
	}

	if (!setupSkirmishGame(mapName, *mapData, players))
		return EXITCODE_ERROR;

	const Int seed = TheGlobalData->m_aiMatchSeed;
	const UnsignedInt maxFrames = static_cast<UnsignedInt>(TheGlobalData->m_aiMatchMaxMinutes) * 60 * LOGICFRAMES_PER_SECOND;

	AsciiString replayName = RecorderClass::getLastReplayFileName();
	replayName.concat(RecorderClass::getReplayExtention());
	AsciiString replayPath = RecorderClass::getReplayDir();
	replayPath.concat(replayName);

	// Remove the replay of an earlier match, so that it cannot be mistaken for the replay of this match.
	if (SystemFiles::exists(replayPath.str()) && !SystemFiles::deleteFile(replayPath.str()))
	{
		printf("Cannot replace replay \"%s\"\n", replayPath.str());
		return EXITCODE_ERROR;
	}

	printf("AI Match Map: %s\n", mapName.str());
	printf("AI Match Seed: %d\n", seed);
	printf("AI Match Time Limit: %d minutes\n", TheGlobalData->m_aiMatchMaxMinutes);
	fflush(stdout);

	// A map.ini can put a GlobalData override in place for the duration of the game, so take what is needed later now.
	const AsciiString replayCopyName = TheGlobalData->m_aiMatchReplayName;
	const AsciiString loadName = TheGlobalData->m_aiMatchLoadName;
	UnsignedInt saveFrame = static_cast<UnsignedInt>(TheGlobalData->m_aiMatchSaveFrame);
	// Named after the replay, so that matches at the same time do not share it.
	AsciiString saveName = RecorderClass::getLastReplayFileName();
	saveName.concat(".sav");

	// Start the game like the skirmish menu does, see reallyDoStart in SkirmishGameOptionsMenu.cpp.
	TheWritableGlobalData->m_mapName = mapName;
	TheSkirmishGameInfo->startGame(0);
	InitRandom(seed);

	// We send the New Game message directly to the command list like RecorderClass::playbackFile does.
	// The Recorder sees it there in the first logic update and starts to record the replay.
	GameMessage *msg = newInstance(GameMessage)(GameMessage::MSG_NEW_GAME);
	msg->appendIntegerArgument(GAME_SKIRMISH);
	msg->appendIntegerArgument(DIFFICULTY_NORMAL);	// not really used; just specified so we can add the game speed last
	msg->appendIntegerArgument(0);									// not really used; just specified so we can add the game speed last
	msg->appendIntegerArgument(TheGlobalData->m_framesPerSecondLimit);	// FPS limit for when the replay is watched
	TheCommandList->appendMessage(msg);

	const DWORD startTimeMillis = GetTickCount();
	const UnsignedInt progressFrameInterval = 10*60*LOGICFRAMES_PER_SECOND;
	// The logic frame does not advance while a script has the time frozen. Give up if that never ends.
	const UnsignedInt maxStalledUpdates = 10*60*LOGICFRAMES_PER_SECOND;
	// The multiplayer scripts end the game a few seconds after it is decided. End it here if they do not.
	const UnsignedInt maxFramesAfterEnd = 30*LOGICFRAMES_PER_SECOND;

	AIMatchResult result;
	Bool hasStarted = FALSE;
	Bool hasRequestedExit = FALSE;
	Bool hasReachedTimeLimit = FALSE;
	Bool hasError = FALSE;
	const UnsignedInt maxStartUpdates = 10;
	UnsignedInt numStartUpdates = 0;
	UnsignedInt lastFrame = 0;
	UnsignedInt numStalledUpdates = 0;
	UnsignedInt lastProgressFrame = 0;
	UnsignedInt lastCRC = 0;

	for (;;)
	{
		// This takes the place of MessageStream::propagateMessages in GameEngine::update. Messages that
		// the logic appends to the stream in one frame are recorded and executed in the next frame,
		// which is the frame that replay playback expects them in.
		TheMessageStream->propagateMessagesWithoutTranslators();

		// The local player posts a logic message whenever this client option differs from the logic state, see Player::update.
		// The option comes from the options file of this client instance, so pin it to the initial logic state to
		// keep the match the same on every machine and in every instance. The observer has no units to retaliate with.
		// It is set in every update, because loading a map.ini with GameData reads the option again.
		TheWritableGlobalData->m_clientRetaliationModeEnabled = FALSE;

		TheGameLogic->UPDATE();

		if (!hasStarted)
		{
			// The first update processes the New Game message and the second update loads the map,
			// see m_startNewGame in GameLogic::update. The map is loaded when the loading flag is off again.
			++numStartUpdates;
			if (!TheGameLogic->isInGame() || TheGameEngine->getQuitting() || numStartUpdates > maxStartUpdates)
			{
				printf("Cannot start the match\n");
				hasError = TRUE;
				break;
			}
			if (TheGameLogic->isLoadingMap())
				continue;

			hasStarted = TRUE;

			// RecorderClass::startRecording does not report it when it cannot create the replay file.
			if (!SystemFiles::exists(replayPath.str()))
			{
				printf("Cannot create replay \"%s\"\n", replayPath.str());
				hasError = TRUE;
				break;
			}

			for (i = 0; i < players.size(); ++i)
			{
				const Int slotIndex = static_cast<Int>(i) + 1;
				const GameSlot *slot = TheSkirmishGameInfo->getConstSlot(slotIndex);
				printf("AI Match Player %d: %s %s Start Position %d\n", slotIndex,
					getPlayerTemplateName(slot->getPlayerTemplate()).str(), getDifficultyName(slot->getState()), slot->getStartPos() + 1);
			}
			fflush(stdout);
		}
		else if (!TheGameLogic->isInGame())
		{
			// The game data was cleared, which also has closed the replay file.
			break;
		}

		const UnsignedInt frame = TheGameLogic->getFrame();
		updateResult(result, players.size());

		// This is the logic CRC of the last frame that the logic has computed one for. It is the same value
		// that goes into the replay, and it makes it easy to see whether two matches ran identically.
		lastCRC = TheGameLogic->getCRC();

		if (saveFrame != 0 && frame >= saveFrame && !hasRequestedExit)
		{
			saveFrame = 0;
			if (!saveAndLoad(saveName, loadName))
			{
				hasError = TRUE;
				break;
			}
			lastCRC = TheGameLogic->getCRC();
		}

		if (frame != lastFrame)
		{
			lastFrame = frame;
			numStalledUpdates = 0;
		}
		else if (++numStalledUpdates > maxStalledUpdates)
		{
			printf("The match does not advance anymore in frame %u\n", frame);
			hasError = TRUE;
			break;
		}

		if (frame >= lastProgressFrame + progressFrameInterval)
		{
			lastProgressFrame = frame;
			printTimes(frame, startTimeMillis);
		}

		if (!hasRequestedExit)
		{
			if (!result.isOver && frame >= maxFrames)
			{
				hasReachedTimeLimit = TRUE;
				hasRequestedExit = TRUE;
			}
			else if (result.isOver && frame >= result.endFrame + maxFramesAfterEnd)
			{
				hasRequestedExit = TRUE;
			}

			if (hasRequestedExit)
			{
				printScores(players.size());

				// This appends the Clear Game Data message, which ends the replay and the game in the next update.
				TheGameLogic->exitGame();
			}
		}
	}

	printTimes(lastFrame, startTimeMillis);

	if (hasError)
	{
		// Do not leave an unfinished replay behind. The reset closes the file without archiving it.
		TheRecorder->reset();
		SystemFiles::deleteFile(replayPath.str());

		printf("AI Match Result: Error\n");
		fflush(stdout);
		return EXITCODE_ERROR;
	}

	if (!SystemFiles::exists(replayPath.str()))
	{
		printf("The match did not record replay \"%s\"\n", replayPath.str());
		printf("AI Match Result: Error\n");
		fflush(stdout);
		return EXITCODE_ERROR;
	}

	if (replayCopyName.isNotEmpty())
	{
		AsciiString copyPath = RecorderClass::getReplayDir();
		copyPath.concat(replayCopyName);
		if (!copyPath.endsWithNoCase(RecorderClass::getReplayExtention().str()))
			copyPath.concat(RecorderClass::getReplayExtention());

		if (copyPath.compareNoCase(replayPath) == 0)
		{
			// The replay already has the requested name.
		}
		else if (SystemFiles::copyFile(replayPath.str(), copyPath.str(), FALSE))
		{
			replayPath = copyPath;
		}
		else
		{
			printf("Cannot copy replay \"%s\" to \"%s\"\n", replayPath.str(), copyPath.str());
			hasError = TRUE;
		}
	}
	printf("AI Match Replay: %s\n", replayPath.str());
	printf("AI Match Frames: %u\n", lastFrame);
	printf("AI Match Last CRC: %8.8X\n", lastCRC);

	int exitCode = EXITCODE_FINISHED;
	if (result.isOver)
	{
		Bool hasWinner = FALSE;
		for (i = 0; i < players.size(); ++i)
		{
			const Int slotIndex = static_cast<Int>(i) + 1;
			if (!result.isWinner[slotIndex])
				continue;

			hasWinner = TRUE;
			const GameSlot *slot = TheSkirmishGameInfo->getConstSlot(slotIndex);
			printf("AI Match Result: Winner Player %d %s %s\n", slotIndex,
				getPlayerTemplateName(slot->getPlayerTemplate()).str(), getDifficultyName(slot->getState()));
		}
		if (!hasWinner)
		{
			printf("AI Match Result: Draw\n");
		}
		printf("AI Match End Frame: %u\n", result.endFrame);
	}
	else if (hasReachedTimeLimit)
	{
		printf("AI Match Result: Time Limit\n");
		printf("AI Match End Frame: %u\n", lastFrame);
		exitCode = EXITCODE_TIME_LIMIT;
	}
	else
	{
		// The game ended without a decision, for example because a script of the map ended it.
		printf("AI Match Result: Undecided\n");
		printf("AI Match End Frame: %u\n", lastFrame);
		exitCode = EXITCODE_ERROR;
	}
	fflush(stdout);

	return hasError ? static_cast<int>(EXITCODE_ERROR) : exitCode;
}
