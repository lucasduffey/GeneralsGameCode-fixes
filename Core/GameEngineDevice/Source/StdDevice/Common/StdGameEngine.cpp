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

#include "StdDevice/Common/StdGameEngine.h"

#include "Common/AudioSettings.h"
#include "Common/BIGFileSystem.h"
#include "Common/Debug.h"
#include "Common/GameMemory.h"
#include "Common/MessageStream.h"
#include "GameClient/Display.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/IMEManager.h"
#include "GameLogic/GameLogic.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "MiniaudioDevice/MiniaudioManager.h"
#include "StdDevice/Common/StdAudioManagerDummy.h"
#include "StdDevice/Common/StdLocalFileSystem.h"
#include "StdDevice/GameClient/StdKeyboard.h"
#include "StdDevice/GameClient/StdMouse.h"
#include "W3DDevice/Common/W3DFunctionLexicon.h"
#include "W3DDevice/Common/W3DModuleFactory.h"
#include "W3DDevice/Common/W3DRadar.h"
#include "W3DDevice/Common/W3DThingFactory.h"
#include "W3DDevice/GameClient/W3DGameClient.h"
#include "W3DDevice/GameClient/W3DParticleSys.h"
#include "W3DDevice/GameLogic/W3DGameLogic.h"

#include <signal.h>

static volatile sig_atomic_t s_quitRequested = 0;

void StdGameEngine::requestQuit()
{
	s_quitRequested = 1;
}

void StdGameEngine::update()
{
	GameEngine::update();

	// The game sets its display mode when it starts and in the options menu. The window follows it.
	if (AppWindow::isOpen() && TheDisplay)
		AppWindow::setDisplayMode(TheDisplay->getWidth(), TheDisplay->getHeight(), TheDisplay->getWindowed());

	waitWhileMinimized();
	serviceWindowsOS();
}

// Like Win32GameEngine::update.
void StdGameEngine::waitWhileMinimized()
{
	while (AppWindow::isMinimized())
	{
		Sleep(5);
		serviceWindowsOS();

		// Keep answering the other players in the lobby.
		if (TheLAN)
		{
			TheLAN->setIsActive(isActive());
			TheLAN->update();
		}

		// A multiplayer game goes on. The client does not draw it.
		if (getQuitting() || TheGameLogic->isInInternetGame() || TheGameLogic->isInLanGame())
			break;
	}
}

// This is the only place where events of the window system enter the game. The engine calls it once for each update,
// and also while it loads a map or plays a movie, so it must handle all waiting events and return without a wait.
void StdGameEngine::serviceWindowsOS()
{
	if (s_quitRequested)
		setQuitting(TRUE);

	AppWindow::processEvents(*this);
}

// The window opens before the engine creates its devices, and only a headless game uses other ones.
static StdKeyboard *getKeyboard()
{
	return dynamic_cast<StdKeyboard *>(TheKeyboard);
}

static StdMouse *getMouse()
{
	return dynamic_cast<StdMouse *>(TheMouse);
}

void StdGameEngine::onKey(KeyDefType key, Bool down)
{
	if (StdKeyboard *keyboard = getKeyboard())
		keyboard->addKey(key, down);

	// Windows reports the enter key as text, and the text fields rely on that.
	if (down && (key == KEY_ENTER || key == KEY_KPENTER))
		onText(UnicodeString(UNITEXT("\r")));
}

void StdGameEngine::onText(const UnicodeString& text)
{
	if (TheIMEManager == nullptr || TheWindowManager == nullptr)
		return;

	for (const WideChar *c = text.str(); *c; ++c)
	{
		// A character can make the game close the text field.
		GameWindow *window = TheIMEManager->isEnabled() ? TheIMEManager->getWindow() : nullptr;
		if (window == nullptr)
			break;
		TheWindowManager->winSendInputMsg(window, GWM_IME_CHAR, *c, 0);
	}
}

void StdGameEngine::onMouseMoved(const ICoord2D& pos)
{
	StdMouse *mouse = getMouse();
	if (mouse == nullptr || !isActive())
		return;

	if (!mouse->isCursorInside())
		mouse->onCursorMovedInside();

	mouse->addMove(pos);
}

void StdGameEngine::onMouseButton(AppWindow::MouseButton button, MouseButtonState state, const ICoord2D& pos)
{
	if (StdMouse *mouse = getMouse())
		mouse->addButton(button, state, pos);
}

void StdGameEngine::onMouseWheel(Int delta, const ICoord2D& pos)
{
	if (StdMouse *mouse = getMouse())
		mouse->addWheel(delta, pos);
}

void StdGameEngine::onMouseLeft()
{
	StdMouse *mouse = getMouse();
	if (mouse && mouse->isCursorInside())
		mouse->onCursorMovedOutside();
}

void StdGameEngine::onFocusChanged(Bool focused)
{
	setIsActive(focused);

	// The game has not seen the keys that changed while another window had the focus.
	if (StdKeyboard *keyboard = getKeyboard())
	{
		keyboard->removeWaitingKeys();
		keyboard->resetKeys();
	}

	if (TheAudio)
	{
		if (focused)
			TheAudio->unmuteAudio(AudioManager::MuteAudioReason_WindowFocus);
		else if (!TheAudio->getAudioSettings()->m_playAudioInBackground)
			TheAudio->muteAudio(AudioManager::MuteAudioReason_WindowFocus);
	}

	if (StdMouse *mouse = getMouse())
	{
		if (focused)
		{
			mouse->regainFocus();
			mouse->refreshCursorCapture();
		}
		else
		{
			mouse->loseFocus();
			if (mouse->isCursorInside())
				mouse->onCursorMovedOutside();
		}
	}
}

void StdGameEngine::onPlacementChanged()
{
	if (StdMouse *mouse = getMouse())
		mouse->refreshCursorCapture();
}

// In a match this first shows the quit menu, and ends the game when the player repeats it. See WM_CLOSE in WinMain.cpp.
void StdGameEngine::onCloseRequested()
{
	if (getQuitting())
		return;

	if (TheMessageStream && TheMessageStream->isReadyForMessages())
		TheMessageStream->appendMessage(GameMessage::MSG_META_DEMO_INSTANT_QUIT);
	else
		setQuitting(TRUE);
}

GameLogic *StdGameEngine::createGameLogic()
{
	return NEW W3DGameLogic;
}

GameClient *StdGameEngine::createGameClient()
{
	return NEW W3DGameClient;
}

ModuleFactory *StdGameEngine::createModuleFactory()
{
	return NEW W3DModuleFactory;
}

ThingFactory *StdGameEngine::createThingFactory()
{
	return NEW W3DThingFactory;
}

FunctionLexicon *StdGameEngine::createFunctionLexicon()
{
	return NEW W3DFunctionLexicon;
}

LocalFileSystem *StdGameEngine::createLocalFileSystem()
{
	return NEW StdLocalFileSystem;
}

ArchiveFileSystem *StdGameEngine::createArchiveFileSystem()
{
	return NEW BIGFileSystem;
}

Radar *StdGameEngine::createRadar(Bool dummy)
{
	if (dummy)
		return NEW RadarDummy;
	return NEW W3DRadar;
}

AudioManager *StdGameEngine::createAudioManager(Bool dummy)
{
	if (dummy)
		return NEW StdAudioManagerDummy;
	return NEW MiniaudioManager;
}

ParticleSystemManager *StdGameEngine::createParticleSystemManager(Bool dummy)
{
	if (dummy)
		return NEW ParticleSystemManagerDummy;
	return NEW W3DParticleSystemManager;
}
