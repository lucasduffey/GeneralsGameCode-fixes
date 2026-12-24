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

#include "GameClient/AppWindow.h"
#include "GameClient/GameWindow.h"
#include "GameClient/IMEManager.h"

IMEManagerInterface *TheIMEManager = nullptr;

// Connects the text field that has the focus to the text input of the window. The system composes Asian text and shows
// the candidates itself, so this manager only remembers the field and never has a composition or candidates of its own.
class AppWindowIMEManager : public IMEManagerInterface
{
public:
	AppWindowIMEManager() : m_window(nullptr), m_disabled(0) {}
	virtual ~AppWindowIMEManager() override { detach(); }

	virtual void init() override {}
	virtual void reset() override {}
	virtual void update() override {}

	virtual void attach(GameWindow *window) override
	{
		if (window == m_window)
			return;

		m_window = window;
		updateTextInput();
	}

	virtual void detach() override { attach(nullptr); }

	virtual void enable() override
	{
		if (m_disabled > 0 && --m_disabled == 0)
			updateTextInput();
	}

	virtual void disable() override
	{
		if (m_disabled++ == 0)
			updateTextInput();
	}

	virtual Bool isEnabled() override { return m_disabled == 0; }
	virtual Bool isAttachedTo(GameWindow *window) override { return m_window == window; }
	virtual GameWindow *getWindow() override { return m_window; }

	virtual Bool isComposing() override { return FALSE; }
	virtual void getCompositionString(UnicodeString &string) override { string.clear(); }
	virtual Int getCompositionCursorPosition() override { return 0; }
	virtual Int getIndexBase() override { return 0; }
	virtual Int getCandidateCount() override { return 0; }
	virtual const UnicodeString *getCandidate(Int) override { return nullptr; }
	virtual Int getSelectedCandidateIndex() override { return 0; }
	virtual Int getCandidatePageSize() override { return 0; }
	virtual Int getCandidatePageStart() override { return 0; }

	// These are for Windows messages only.
	virtual Bool serviceIMEMessage(void *, UnsignedInt, Int, Int) override { return FALSE; }
	virtual Int result() override { return 0; }

private:
	void updateTextInput()
	{
		if (m_window == nullptr || m_disabled > 0)
		{
			AppWindow::stopTextInput();
			return;
		}

		IRegion2D area;
		Int width = 0;
		Int height = 0;
		m_window->winGetScreenPosition(&area.lo.x, &area.lo.y);
		m_window->winGetSize(&width, &height);
		area.hi.x = area.lo.x + width;
		area.hi.y = area.lo.y + height;
		AppWindow::startTextInput(area);
	}

	GameWindow *m_window;
	Int m_disabled;
};

IMEManagerInterface *CreateIMEManagerInterface()
{
	return NEW AppWindowIMEManager;
}
