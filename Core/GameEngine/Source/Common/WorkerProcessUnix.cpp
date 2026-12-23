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

#include "Common/WorkerProcess.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef __linux__
#include <sys/prctl.h>
#endif

WorkerProcess::WorkerProcess()
{
	m_processId = 0;
	m_readHandle = -1;
	m_exitcode = 0;
	m_isDone = false;
}

bool WorkerProcess::startProcess(const std::vector<UnicodeString>& arguments)
{
	m_stdOutput.clear();
	m_isDone = false;

	// Only system calls are safe between fork and exec, so prepare everything before.
	std::vector<AsciiString> texts(arguments.size());
	std::vector<char*> pointers;
	for (size_t i = 0; i < arguments.size(); ++i)
	{
		texts[i].translate(arguments[i]);
		pointers.push_back(const_cast<char*>(texts[i].str()));
	}
	pointers.push_back(nullptr);

	int handles[2];
	if (pipe(handles) != 0)
		return false;
	// The other workers must not inherit these, or the output of this worker does not end with it.
	fcntl(handles[0], F_SETFD, FD_CLOEXEC);
	fcntl(handles[1], F_SETFD, FD_CLOEXEC);
	fcntl(handles[0], F_SETFL, O_NONBLOCK);

#ifdef __linux__
	const pid_t parentId = getpid();
#endif
	const pid_t processId = fork();
	if (processId == 0)
	{
#ifdef __linux__
		// Ends the worker when this process ends in any way.
		// Elsewhere the worker ends when it next writes to its output, because the pipe is closed.
		prctl(PR_SET_PDEATHSIG, SIGKILL);
		if (getppid() != parentId)
			_exit(127);
#endif
		signal(SIGPIPE, SIG_DFL);
		dup2(handles[1], STDOUT_FILENO);
		dup2(handles[1], STDERR_FILENO);
		execv(pointers[0], &pointers[0]);
		_exit(127);
	}

	close(handles[1]);
	if (processId == -1)
	{
		close(handles[0]);
		return false;
	}

	m_processId = processId;
	m_readHandle = handles[0];
	return true;
}

bool WorkerProcess::isRunning() const
{
	return m_processId != 0;
}

bool WorkerProcess::isDone() const
{
	return m_isDone;
}

DWORD WorkerProcess::getExitCode() const
{
	return m_exitcode;
}

AsciiString WorkerProcess::getStdOutput() const
{
	return m_stdOutput;
}

bool WorkerProcess::fetchStdOutput()
{
	while (true)
	{
		char buffer[1024];
		const ssize_t size = read(m_readHandle, buffer, ARRAY_SIZE(buffer) - 1);
		if (size > 0)
		{
			buffer[size] = 0;
			m_stdOutput.concat(buffer);
		}
		else if (size == 0)
		{
			return true;
		}
		else if (errno != EINTR)
		{
			return errno != EAGAIN;
		}
	}
}

void WorkerProcess::update()
{
	if (!isRunning())
		return;

	if (!fetchStdOutput())
	{
		// There is still potential output pending
		return;
	}

	int status = 0;
	pid_t result;
	do
		result = waitpid(m_processId, &status, 0);
	while (result == -1 && errno == EINTR);

	// A worker that a signal has ended did not succeed.
	m_exitcode = result == m_processId && WIFEXITED(status) ? WEXITSTATUS(status) : 1;
	m_processId = 0;
	close(m_readHandle);
	m_readHandle = -1;
	m_isDone = true;
}

void WorkerProcess::kill()
{
	if (!isRunning())
		return;

	::kill(m_processId, SIGKILL);
	while (waitpid(m_processId, nullptr, 0) == -1 && errno == EINTR) {}
	m_processId = 0;
	close(m_readHandle);
	m_readHandle = -1;

	m_stdOutput.clear();
	m_isDone = false;
}
