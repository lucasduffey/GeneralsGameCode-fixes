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

#include "Download.h"

#include <Utility/compat.h>
#include <string.h>

// The patches that this library downloads are Windows programs, so the other platforms do not download them.
// A download fails here in the same way as one from a server that does not answer.

Cftp::Cftp()
{
}

Cftp::~Cftp()
{
}

HRESULT CDownload::DownloadFile(LPCSTR server, LPCSTR username, LPCSTR password, LPCSTR file, LPCSTR localfile, LPCSTR regkey, bool)
{
	if (m_Status != DOWNLOADSTATUS_NONE)
	{
		return DOWNLOAD_STATUSERROR;
	}
	if (server == nullptr || username == nullptr || password == nullptr || file == nullptr || localfile == nullptr || regkey == nullptr)
	{
		return DOWNLOAD_PARAMERROR;
	}

	strlcpy(m_LastLocalFile, localfile, sizeof(m_LastLocalFile));
	m_Status = DOWNLOADSTATUS_GO;
	return S_OK;
}

HRESULT CDownload::GetLastLocalFile(char* local_file, int maxlen)
{
	if (local_file == nullptr)
	{
		return E_FAIL;
	}
	strlcpy(local_file, m_LastLocalFile, maxlen);
	return S_OK;
}

HRESULT CDownload::Abort()
{
	m_Status = DOWNLOADSTATUS_NONE;
	return S_OK;
}

HRESULT CDownload::PumpMessages()
{
	if (m_Status == DOWNLOADSTATUS_GO)
	{
		m_Status = DOWNLOADSTATUS_NONE;
		Listener->OnError(DOWNLOADEVENT_COULDNOTCONNECT);
		return DOWNLOAD_NETWORKERROR;
	}
	return DOWNLOAD_SUCCEEDED;
}
