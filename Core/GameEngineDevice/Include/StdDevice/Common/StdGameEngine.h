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

#include "Common/GameEngine.h"
#include "GameClient/AppWindow.h"

/** The game engine for the platforms without Win32. It creates the devices of the game and owns the event loop. */
class StdGameEngine : public GameEngine, private AppWindow::EventHandler
{
public:
	virtual void update() override;
	virtual void serviceWindowsOS() override;

	/// Makes the engine quit at its next update. A signal handler can call this.
	static void requestQuit();

protected:
	virtual GameLogic *createGameLogic() override;
	virtual GameClient *createGameClient() override;
	virtual ModuleFactory *createModuleFactory() override;
	virtual ThingFactory *createThingFactory() override;
	virtual FunctionLexicon *createFunctionLexicon() override;
	virtual LocalFileSystem *createLocalFileSystem() override;
	virtual ArchiveFileSystem *createArchiveFileSystem() override;
	virtual Radar *createRadar(Bool dummy) override;
	virtual AudioManager *createAudioManager(Bool dummy) override;
	virtual ParticleSystemManager *createParticleSystemManager(Bool dummy) override;

private:
	virtual void onKey(KeyDefType key, Bool down) override;
	virtual void onText(const UnicodeString& text) override;
	virtual void onMouseMoved(const ICoord2D& pos) override;
	virtual void onMouseButton(AppWindow::MouseButton button, MouseButtonState state, const ICoord2D& pos) override;
	virtual void onMouseWheel(Int delta, const ICoord2D& pos) override;
	virtual void onMouseLeft() override;
	virtual void onFocusChanged(Bool focused) override;
	virtual void onPlacementChanged() override;
	virtual void onCloseRequested() override;

	void waitWhileMinimized();
};
