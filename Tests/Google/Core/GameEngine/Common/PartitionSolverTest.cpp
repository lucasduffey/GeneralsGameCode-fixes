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
#include "Common/PartitionSolver.h"

// Players on different systems must load their transports in the same way, or their games go out of sync.
TEST(PartitionSolver, UnitsOfTheSameSizeKeepTheirOrder)
{
#if RETAIL_COMPATIBLE_CRC
	GTEST_SKIP() << "The original order depends on the compiler's library";
#else
	const Int unitCount = 60;
	const Int transportCount = 20;
	const Int seats = 5;
	EntriesVec units;
	for (Int i = 0; i < unitCount; ++i)
		units.push_back(PairObjectIDAndUInt((ObjectID)(1000 + i), i % 2 == 0 ? 1 : 2));
	SpacesVec transports;
	for (Int i = 0; i < transportCount; ++i)
		transports.push_back(PairObjectIDAndUInt((ObjectID)(2000 + i), seats));

	PartitionSolver solver(units, transports, PREFER_FAST_SOLUTION);
	solver.solve();
	const SolutionVec& solution = solver.getSolution();
	ASSERT_EQ(solution.size(), (size_t)unitCount);

	// The 30 large units come first, two in each transport. The small ones fill the one seat that is left in
	// each of these 15 transports, and then the next ones.
	for (Int i = 0; i < unitCount; ++i)
	{
		SCOPED_TRACE(i);
		const Bool isLarge = i < 30;
		const Int nth = isLarge ? i : i - 30;
		EXPECT_EQ(solution[i].first, (ObjectID)(1000 + 2 * nth + (isLarge ? 1 : 0)));
		const Int transport = isLarge ? nth / 2 : nth < 15 ? nth : 15 + (nth - 15) / seats;
		EXPECT_EQ(solution[i].second, (ObjectID)(2000 + transport));
	}
#endif
}
