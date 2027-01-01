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

#pragma once

class AIMatchSimulation
{
public:

	enum ExitCode
	{
		EXITCODE_FINISHED = 0,	///< The match ended with a winner or with a draw
		EXITCODE_ERROR = 1,			///< The match could not be started or did not run to its end
		EXITCODE_TIME_LIMIT = 2,	///< The match was stopped at the time limit without a winner
	};

	// TheSuperHackers @feature Headless AI versus AI skirmish match.
	// Returns true if the game was started with -aimatch.
	static Bool isEnabled();

	// Plays one skirmish match between computer players without graphics and as fast as possible.
	// The local player is an observer, exactly as in a skirmish or network game that a human watches.
	// The match is recorded as a regular replay and the result is printed to stdout.
	// Returns one of the exit codes above.
	static int simulateMatch();
};
